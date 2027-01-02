/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_mm68k.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cfm_bridge.h"
#include "cfm_trace.h"
#include "classic_toolbox.h"
#include "classic_trapcall.h"

enum {
	FRAME_68000 = 6, FRAME_68010 = 8,    /* the exception frame: SR, pc, and from the 68010 the format and vector word */
	VECTOR_LINE_A = 10,
	SR_X = 0x10, SR_CCR = 0x1F, SR_N = 8, SR_Z = 4, SR_SUPERVISOR = 0x2000,
	TRAP_TOOLBOX = 0x0800, TRAP_AUTOPOP = 0x0400, TRAP_RETURNS_A0 = 0x0100,
	LOWMEM_END = 0x10000, RES_LOAD = 0x0A5E, CURRENT_A5 = 0x904, A5_WORLD_SIZE = 0x10000,
	GET_TRAP_ADDRESS = 0xA146, SET_TRAP_ADDRESS = 0xA047, UNIMPLEMENTED_WORD = 0xA89F,
};

/* One engine: runs from several threads take turns. The thread that has it may take it again (68K code calls PowerPC code that calls 68K
   code), and lets go of it while native code that the 68K code called runs (let_go, take_back). */
static pthread_mutex_t engine_mutex = PTHREAD_MUTEX_INITIALIZER;  /* guards the two below; not held while the engine runs */
static pthread_cond_t engine_free = PTHREAD_COND_INITIALIZER;
static pthread_t engine_owner;
static unsigned engine_held;  /* how many times the owner has it; 0: nobody has it */

static void lock(void)
{
	pthread_mutex_lock(&engine_mutex);
	if (engine_held == 0 || !pthread_equal(engine_owner, pthread_self())) {
		while (engine_held != 0)
			pthread_cond_wait(&engine_free, &engine_mutex);
		engine_owner = pthread_self();
	}
	engine_held++;
	pthread_mutex_unlock(&engine_mutex);
}

static void unlock(void)
{
	pthread_mutex_lock(&engine_mutex);
	if (--engine_held == 0)
		pthread_cond_broadcast(&engine_free);
	pthread_mutex_unlock(&engine_mutex);
}

/* Around a native routine that 68K code called. The routine may wait for another thread that calls 68K code back: SndDisposeChannel waits
   for the channel's thread, which may be about to call the channel's 68K callback. That run is nested in the one that called the routine,
   on the same 68K stack, as an interrupt is on a 68K Macintosh; so the caller goes on only when the runs above its own have ended. */
struct engine_left {
	unsigned held, depth;
};

static struct engine_left let_go(const struct cfm_mm68k *mm)
{
	struct engine_left left;

	pthread_mutex_lock(&engine_mutex);
	left.held = engine_held;
	left.depth = mm->m.depth;
	engine_held = 0;
	pthread_cond_broadcast(&engine_free);
	pthread_mutex_unlock(&engine_mutex);
	return left;
}

static void take_back(const struct cfm_mm68k *mm, const struct engine_left *left)
{
	pthread_mutex_lock(&engine_mutex);
	while (engine_held != 0 || mm->m.depth != left->depth)
		pthread_cond_wait(&engine_free, &engine_mutex);
	engine_owner = pthread_self();
	engine_held = left->held;
	pthread_mutex_unlock(&engine_mutex);
}

/* ---- guest memory, as 68K code sees it ---- */

/* The block of low memory that both CPUs see: the one the config names, else the window of the classic Toolbox state (its backing store, which the
   launcher registers once the process has set it up), else none */
static uint32_t lowmem_block(const struct cfm_mm68k *mm)
{
	if (mm->config.lowmem != 0)
		return mm->config.lowmem;
	if (mm->config.tb != NULL && mm->config.tb->lowmem != NULL && (uint64_t)(uintptr_t)mm->config.tb->lowmem <= UINT32_MAX)
		return (uint32_t)(uintptr_t)mm->config.tb->lowmem;
	return 0;
}

static uint8_t *access_guest(struct cfm_mm68k *mm, uint32_t address, uint32_t length)
{
	if ((uint64_t)address + length > (uint64_t)UINT32_MAX + 1)
		return NULL;
	if (address < LOWMEM_END) {
		/* the low-memory block stands for these addresses; a read that crosses its end is not served */
		if (lowmem_block(mm) == 0 || (uint64_t)address + length > LOWMEM_END)
			return NULL;
		return mm->config.guest(mm->config.guest_ctx, lowmem_block(mm) + address, length);
	}
	return mm->config.guest(mm->config.guest_ctx, address, length);
}

static int rd(struct cfm_mm68k *mm, uint32_t address, unsigned size, uint32_t *value)
{
	const uint8_t *p = access_guest(mm, address, size);
	uint32_t v = 0;
	unsigned i;

	if (p == NULL)
		return 0;
	for (i = 0; i < size; i++)
		v = v << 8 | p[i];
	*value = v;
	return 1;
}

static int wr(struct cfm_mm68k *mm, uint32_t address, unsigned size, uint32_t value)
{
	uint8_t *p = access_guest(mm, address, size);
	unsigned i;

	if (p == NULL)
		return 0;
	for (i = 0; i < size; i++)
		p[i] = (uint8_t)(value >> (8 * (size - 1 - i)));
	return 1;
}

/* ResLoad is a global of the Resource Manager that programs read as well as set with SetResLoad (Inside Macintosh: More Macintosh
   Toolbox, Resource Manager): 68K code saves the byte, turns loading on, and restores what it saved. push puts the value of the
   process in the byte before 68K code runs, pull hands back one that the code has changed. */
static void push_res_load(struct cfm_mm68k *mm)
{
	uint8_t *p = mm->config.res_load != NULL ? access_guest(mm, RES_LOAD, 1) : NULL;

	if (p != NULL)
		*p = mm->res_load = mm->config.res_load() != 0;
}

static void pull_res_load(struct cfm_mm68k *mm)
{
	const uint8_t *p = mm->config.res_load != NULL && mm->config.set_res_load != NULL ? access_guest(mm, RES_LOAD, 1) : NULL;

	if (p != NULL && *p != mm->res_load) {
		mm->res_load = *p;
		mm->config.set_res_load(*p != 0);
	}
}

uint32_t cfm_mm68k_lowmem(const struct cfm_mm68k *mm)
{
	return lowmem_block(mm);
}

uint32_t cfm_mm68k_read32(struct cfm_mm68k *mm, uint32_t address)
{
	uint32_t v = 0;

	rd(mm, address, 4, &v);
	return v;
}

static int fail(struct cfm_mm68k *mm, const char *format, uint32_t a, uint32_t b)
{
	snprintf(mm->message, sizeof mm->message, format, (unsigned)a, (unsigned)b);
	return 0;
}

/* ---- the table of descriptors ---- */

static struct cfm_mm68k_desc *find_desc(struct cfm_mm68k *mm, uint32_t thunk)
{
	size_t i;

	for (i = 0; i < mm->count; i++)
		if (mm->desc[i].thunk == thunk)
			return &mm->desc[i];
	return NULL;
}

static int add_desc(struct cfm_mm68k *mm, const struct cfm_mm68k_desc *d)
{
	if (mm->count == mm->capacity) {
		size_t capacity = mm->capacity != 0 ? 2 * mm->capacity : 32;
		struct cfm_mm68k_desc *n = realloc(mm->desc, capacity * sizeof *n);

		if (n == NULL)
			return 0;
		mm->desc = n;
		mm->capacity = capacity;
	}
	mm->desc[mm->count++] = *d;
	return 1;
}

int cfm_mm68k_init(struct cfm_mm68k *mm, const struct cfm_mm68k_config *config)
{
	memset(mm, 0, sizeof *mm);
	mm->config = *config;
	if (config->host->flush == NULL || config->guest == NULL)
		return 0;
	cfm_codepool_init(&mm->pool, config->host);
	return 1;
}

void cfm_mm68k_destroy(struct cfm_mm68k *mm)
{
	if (mm->open)
		cfm_m68k_close(&mm->m);
	free(mm->desc);
	free(mm->vbl_tasks);
	memset(mm, 0, sizeof *mm);
}

/* ---- the thunk of a 68K routine ---- */

static const uint32_t INSN_LHZ_R12_0_R1 = 0xA1810000u, INSN_LIS_R10 = 0x3D400000u, INSN_ORI_R10_R10 = 0x614A0000u,
	INSN_LIS_R12 = 0x3D800000u, INSN_ORI_R12_R12 = 0x618C0000u, INSN_MTCTR_R12 = 0x7D8903A6u, INSN_BCTR = 0x4E800420u;

/* The thunk of the 68K routine number id: the marker of cfm_upp.h, r10 = id, and a jump to the bridge entry, which finds the routine by
   its number. r3 to r9 are the parameters of a call as they came. */
static void direct_words(uint32_t id, uint32_t entry, uint32_t words[CFM_THUNK_WORDS])
{
	words[0] = INSN_LHZ_R12_0_R1;
	words[1] = INSN_LIS_R10 | (id >> 16);
	words[2] = INSN_ORI_R10_R10 | (id & 0xFFFFu);
	words[3] = INSN_LIS_R12 | (entry >> 16);
	words[4] = INSN_ORI_R12_R12 | (entry & 0xFFFFu);
	words[5] = INSN_MTCTR_R12;
	words[6] = INSN_BCTR;
}

int cfm_mm68k_new_descriptor(struct cfm_mm68k *mm, uint32_t proc, uint32_t proc_info, uint32_t *descriptor)
{
	struct cfm_procinfo info;
	struct cfm_mm68k_desc d;
	uint32_t words[CFM_THUNK_WORDS];
	size_t i;
	int ok = 0;

	if (cfm_procinfo_decode(proc_info, &info) != CFM_MM_OK)
		return 0;
	lock();
	for (i = 0; i < mm->count; i++)
		if (mm->desc[i].isa == CFM_ISA_M68K && mm->desc[i].proc == proc && mm->desc[i].proc_info == proc_info) {
			*descriptor = mm->desc[i].thunk;
			ok = 1;
			goto done;
		}
	if (mm->entry == 0 && mm->config.host->bridge != NULL) {
		const struct cfm_bridge_routine *r = cfm_bridge_find("MixedMode", CFM_BRIDGE_CALL_68K);

		if (r != NULL)
			mm->config.host->bridge(mm->config.host->ctx, r, &mm->entry);
	}
	if (mm->entry == 0)
		goto done;
	direct_words((uint32_t)mm->count, mm->entry, words);
	if (!cfm_codepool_put(&mm->pool, words, CFM_THUNK_WORDS, &d.thunk))
		goto done;
	d.proc = proc;
	d.proc_info = proc_info;
	d.isa = CFM_ISA_M68K;
	d.needs_preparing = 0;
	if (!add_desc(mm, &d))
		goto done;
	*descriptor = d.thunk;
	ok = 1;
done:
	unlock();
	return ok;
}

int cfm_mm68k_note_powerpc(struct cfm_mm68k *mm, uint32_t thunk, uint32_t vector, uint32_t proc_info)
{
	struct cfm_mm68k_desc *d, n;
	int ok = 1;

	lock();
	d = find_desc(mm, thunk);
	if (d != NULL) {
		d->proc = vector;
		d->proc_info = proc_info;
		d->isa = CFM_ISA_POWERPC;
	} else {
		n.thunk = thunk; n.proc = vector; n.proc_info = proc_info; n.isa = CFM_ISA_POWERPC; n.needs_preparing = 0;
		ok = add_desc(mm, &n);
	}
	unlock();
	return ok;
}

static int rd_read(void *ctx, uint32_t address, unsigned size, uint32_t *value)
{
	return rd(ctx, address, size, value);
}

/* A RoutineDescriptor record at upp: its first word is 0xAAFE; the record of the ISA wanted (or any), as proc, proc_info and isa */
static int parse_rd(struct cfm_mm68k *mm, uint32_t upp, uint32_t want_isa, struct cfm_mm68k_desc *out)
{
	struct cfm_rd_record r;

	if (!cfm_rd_parse(rd_read, mm, upp, want_isa, &r))
		return 0;
	out->thunk = upp; out->proc = cfm_rd_proc_address(upp, &r); out->proc_info = r.proc_info; out->isa = r.isa;
	out->needs_preparing = (r.flags & CFM_RD_FLAG_NEEDS_PREPARING) != 0;
	return 1;
}

/* What upp stands for, for a caller whose own ISA is want_isa: a descriptor of the table, or a record */
static int resolve_upp(struct cfm_mm68k *mm, uint32_t upp, uint32_t want_isa, struct cfm_mm68k_desc *out)
{
	const struct cfm_mm68k_desc *d = find_desc(mm, upp);

	if (d != NULL) {
		*out = *d;
		return 1;
	}
	return parse_rd(mm, upp, want_isa, out);
}

int cfm_mm68k_is_68k(struct cfm_mm68k *mm, uint32_t upp)
{
	struct cfm_mm68k_desc d;
	int r;

	lock();
	r = resolve_upp(mm, upp, CFM_ISA_POWERPC, &d) && d.isa == CFM_ISA_M68K;
	unlock();
	return r;
}

/* ---- the engine ---- */

static int serve(void *ctx, struct cfm_m68k *m, uint32_t stub, struct cfm_m68k_cpu *cpu, const char **why);

/* Maps the block that A5 points into; the A5 of every top-level call of 68K code starts there */
static int host_a5_world(struct cfm_mm68k *mm)
{
	uint8_t *block;
	uint32_t at;

	if (!mm->config.host->map(mm->config.host->ctx, A5_WORLD_SIZE, &block, &at))
		return 0;
	mm->persist_a[5] = at + A5_WORLD_SIZE / 2;
	return 1;
}

static int ensure_engine(struct cfm_mm68k *mm)
{
	struct cfm_m68k_config c;
	struct cfm_m68k_error e;

	if (mm->open)
		return !mm->broken;
	memset(&c, 0, sizeof c);
	c.model = mm->config.model;
	c.stack_size = 0x40000;
	c.lowmem = lowmem_block(mm);
	c.stubs = mm->config.stubs;
	c.nstubs = mm->config.nstubs;
	c.stubs_host = mm->config.stubs_host;
	if (cfm_m68k_open_config(&mm->m, mm->config.host, &c, &e) != CFM_M68K_OK) {
		cfm_m68k_error_message(&e, mm->message, sizeof mm->message);
		return 0;
	}
	mm->m.hooks.ctx = mm;
	mm->m.hooks.serve = serve;
	mm->open = 1;
	/* A5 of 68K code: the application's A5 world, which a PowerPC application has none of. Code that was built for one uses A5 to reach its
	   globals, and with A5 zero it would read and write the low-memory globals instead; the world is a zeroed block with A5 in the middle, as
	   CurrentA5 says (GUESS M12) */
	if (host_a5_world(mm))
		wr(mm, CURRENT_A5, 4, mm->persist_a[5]);
	return 1;
}

/* ---- parameters: PowerPC words to a 68K stack or registers, and back ---- */

static unsigned pascal_slot(unsigned size)
{
	return size <= 2 ? 2 : 4;  /* a byte or a word takes 2 bytes on the 68K stack in the Pascal convention, a long 4 */
}

/* Where a Pascal 1-byte value is in its 2-byte slot: the high byte, as the Toolbox's Booleans are (GUESS M6) */
static uint32_t slot_value_offset(unsigned size)
{
	(void)size;
	return 0;
}

static uint32_t narrow(uint32_t v, unsigned size)
{
	return size == 1 ? v & 0xFFu : size == 2 ? v & 0xFFFFu : v;
}

/* Register of a procedure information (D0 to D3 are 0 to 3, A0 to A3 4 to 7) in cpu: *where gets a pointer to its 32 bits */
static uint32_t *cpu_reg(struct cfm_m68k_cpu *cpu, unsigned reg)
{
	return reg < 4 ? &cpu->d[reg] : &cpu->a[reg - 4];
}

/* Starts a call of the 68K routine at proc on the registers in cpu (the stack in cpu->a[7]) with the parameters args
   (described by info). Stores where a Pascal result will be in *result_at. */
static int push_call(struct cfm_mm68k *mm, const struct cfm_procinfo *info, const uint32_t *args, struct cfm_m68k_cpu *cpu,
	uint32_t *result_at)
{
	uint32_t sp = cpu->a[7];
	unsigned i;

	*result_at = 0;
	switch (info->convention) {
	case CFM_CONV_PASCAL:
		/* the room for the result first, then the parameters left to right: the last one is the nearest to the return address */
		if (info->result_size != 0) {
			sp -= pascal_slot(info->result_size);
			if (!wr(mm, sp, pascal_slot(info->result_size), 0))
				return 0;
			*result_at = sp;
		}
		for (i = 0; i < info->count; i++) {
			unsigned slot = pascal_slot(info->size[i]);

			sp -= slot;
			if (info->size[i] == 1 ? !wr(mm, sp + slot_value_offset(1), 1, args[i]) : !wr(mm, sp, slot, narrow(args[i], info->size[i])))
				return 0;
		}
		break;
	case CFM_CONV_C:
	case CFM_CONV_THINK_C:
		/* right to left, each parameter as a long: the first is the nearest to the return address */
		for (i = info->count; i > 0; i--) {
			sp -= 4;
			if (!wr(mm, sp, 4, narrow(args[i - 1], info->size[i - 1])))
				return 0;
		}
		break;
	case CFM_CONV_REGISTER:
		for (i = 0; i < info->count; i++)
			*cpu_reg(cpu, info->reg[i]) = narrow(args[i], info->size[i]);
		break;
	default:
		return fail(mm, "procedure information 0x%x is not a convention that the 68K side serves%.0u", info->convention, 0);
	}
	sp -= 4;
	if (!wr(mm, sp, 4, cfm_m68k_return_address(&mm->m)))
		return 0;
	cpu->a[7] = sp;
	return 1;
}

/* The result of a call that has returned, from the registers in cpu or the stack at result_at */
static uint32_t pull_result(struct cfm_mm68k *mm, const struct cfm_procinfo *info, const struct cfm_m68k_cpu *cpu, uint32_t result_at)
{
	uint32_t v = 0;

	if (info->result_size == 0)
		return 0;
	switch (info->convention) {
	case CFM_CONV_PASCAL:
		rd(mm, result_at + (info->result_size == 1 ? slot_value_offset(1) : 0), info->result_size, &v);
		return v;
	case CFM_CONV_REGISTER:
		return narrow(info->result_reg < 4 ? cpu->d[info->result_reg] : cpu->a[info->result_reg - 4], info->result_size);
	default:
		return narrow(cpu->d[0], info->result_size);
	}
}

/* ---- PowerPC to 68K ---- */

/* The registers a call from PowerPC starts with: those that the 68K routines of the process left (D2 to D7, A2 to A6), or, when the
   call is nested in a 68K run, that run's registers at its stop; the rest cleared; supervisor mode, as classic Mac OS ran programs */
static void start_cpu(struct cfm_mm68k *mm, struct cfm_m68k_cpu *cpu)
{
	unsigned i;

	memset(cpu, 0, sizeof *cpu);
	if (mm->m.depth > 0) {
		*cpu = mm->serving[mm->m.depth - 1];
	} else {
		for (i = 2; i < 8; i++)
			cpu->d[i] = mm->persist_d[i];
		for (i = 2; i < 7; i++)
			cpu->a[i] = mm->persist_a[i];
	}
	cpu->a[7] = cfm_m68k_stack(&mm->m);
	cpu->sr = SR_SUPERVISOR;
}

/* The traced run (DARLING_PPC_TRACE=calls) of 68K code from PowerPC code: the routine, the parameter words and the result */
static const char *run_untraced(struct cfm_mm68k *mm, uint32_t proc, const struct cfm_procinfo *info, const uint32_t *args, uint32_t *result);

static const char *run(struct cfm_mm68k *mm, uint32_t proc, const struct cfm_procinfo *info, const uint32_t *args, uint32_t *result)
{
	const char *m;
	char words[CFM_INVOKE_ARGS * 12];
	unsigned i, n = 0;

	if (!(cfm_trace_flags() & CFM_TRACE_CALLS))
		return run_untraced(mm, proc, info, args, result);
	words[0] = 0;
	for (i = 0; i < info->count && i < CFM_INVOKE_ARGS; i++)
		n += (unsigned)snprintf(words + n, sizeof words - n, "%s0x%x", i != 0 ? ", " : "", args[i]);
	cfm_trace_log("mixedmode ppc->68k 0x%08x(%s)", proc, words);
	*result = 0;
	m = run_untraced(mm, proc, info, args, result);
	if (m != NULL)
		cfm_trace_log("mixedmode ppc->68k 0x%08x stopped: %s", proc, m);
	else
		cfm_trace_log("mixedmode ppc->68k 0x%08x = 0x%x", proc, *result);
	return m;
}

static const char *run_untraced(struct cfm_mm68k *mm, uint32_t proc, const struct cfm_procinfo *info, const uint32_t *args, uint32_t *result)
{
	struct cfm_m68k_cpu cpu;
	struct cfm_m68k_error e;
	uint32_t result_at;
	unsigned i;

	if (!ensure_engine(mm))
		return mm->message;
	start_cpu(mm, &cpu);
	if (!push_call(mm, info, args, &cpu, &result_at))
		return mm->message[0] != 0 ? mm->message : "the 68K stack cannot be written";
	cpu.pc = proc;
	push_res_load(mm);
	if (cfm_m68k_exec(&mm->m, &cpu, &e) != CFM_M68K_OK) {
		cfm_m68k_error_message(&e, mm->message, sizeof mm->message);
		if (mm->m.depth == 0)
			mm->broken = 1;
		return mm->message;
	}
	pull_res_load(mm);
	*result = pull_result(mm, info, &cpu, result_at);
	if (mm->m.depth == 0) {
		for (i = 2; i < 8; i++)
			mm->persist_d[i] = cpu.d[i];
		for (i = 2; i < 7; i++)
			mm->persist_a[i] = cpu.a[i];
	}
	return NULL;
}

const char *cfm_mm68k_call(struct cfm_mm68k *mm, uint32_t upp, uint32_t proc_info, const uint32_t *args, uint32_t *result)
{
	struct cfm_mm68k_desc d;
	struct cfm_procinfo info;
	const char *m;

	lock();
	if (!resolve_upp(mm, upp, CFM_ISA_M68K, &d) || d.isa != CFM_ISA_M68K) {
		snprintf(mm->message, sizeof mm->message, "0x%08x is not a routine descriptor of a 68K routine", (unsigned)upp);
		m = mm->message;
	} else if (cfm_procinfo_decode(proc_info, &info) != CFM_MM_OK && cfm_procinfo_decode(d.proc_info, &info) != CFM_MM_OK) {
		m = "the procedure information of a 68K routine is not one that is served";
	} else {
		m = run(mm, d.proc, &info, args, result);
	}
	unlock();
	return m;
}

const char *cfm_mm68k_call_code(struct cfm_mm68k *mm, uint32_t proc, uint32_t proc_info, const uint32_t *args, uint32_t *result)
{
	struct cfm_procinfo info;
	const char *m;

	if (cfm_procinfo_decode(proc_info, &info) != CFM_MM_OK)
		return "the procedure information of a 68K routine is not one that is served";
	lock();
	m = run(mm, proc, &info, args, result);
	unlock();
	return m;
}

int cfm_mm68k_owns_task(struct cfm_mm68k *mm, uint32_t task)
{
	size_t i;
	int found = 0;

	lock();
	for (i = 0; i < mm->vbl_count && !found; i++)
		found = mm->vbl_tasks[i] == task;
	unlock();
	return found;
}

/* VInstall (0xA033) and SlotVInstall (0xA06F) from 68K code take the task's routine to be 68K code; VRemove (0xA034) and SlotVRemove (0xA070) forget the task */
static void note_vbl_task(struct cfm_mm68k *mm, uint16_t word, uint32_t task)
{
	size_t i;
	unsigned trap = word & 0xFFu;

	if ((word & 0xF800u) != 0xA000u)
		return;
	if (trap == 0x33 || trap == 0x6F) {
		for (i = 0; i < mm->vbl_count; i++)
			if (mm->vbl_tasks[i] == task)
				return;
		if (mm->vbl_count == mm->vbl_capacity) {
			size_t capacity = mm->vbl_capacity != 0 ? 2 * mm->vbl_capacity : 8;
			uint32_t *n = realloc(mm->vbl_tasks, capacity * sizeof *n);

			if (n == NULL)
				return;
			mm->vbl_tasks = n;
			mm->vbl_capacity = capacity;
		}
		mm->vbl_tasks[mm->vbl_count++] = task;
	} else if (trap == 0x34 || trap == 0x70) {
		for (i = 0; i < mm->vbl_count; i++)
			if (mm->vbl_tasks[i] == task) {
				mm->vbl_tasks[i] = mm->vbl_tasks[--mm->vbl_count];
				return;
			}
	}
}

const char *cfm_mm68k_call_direct(struct cfm_mm68k *mm, const uint32_t regs[CFM_INVOKE_ARGS], uint32_t *result)
{
	struct cfm_procinfo info;
	const char *m;
	uint32_t id = regs[CFM_INVOKE_ARGS - 1];

	lock();
	if (id >= mm->count || mm->desc[id].isa != CFM_ISA_M68K || cfm_procinfo_decode(mm->desc[id].proc_info, &info) != CFM_MM_OK) {
		m = "a call of a 68K routine descriptor that this process did not make";
	} else if (info.count > CFM_INVOKE_ARGS - 1) {
		m = "a direct call of a 68K routine takes at most seven parameters";
	} else {
		uint32_t r = 0;

		m = run(mm, mm->desc[id].proc, &info, regs, &r);
		*result = r;
	}
	unlock();
	return m;
}

/* ---- the 68K side stops: exceptions, traps, descriptors ---- */

static int read_pc_word(struct cfm_mm68k *mm, uint32_t pc, uint16_t *word)
{
	uint32_t v;

	if (!rd(mm, pc, 2, &v))
		return 0;
	*word = (uint16_t)v;
	return 1;
}

static int rd_cb(void *mm, uint32_t address, unsigned size, uint32_t *value)
{
	return rd(mm, address, size, value);
}

/* 68K code calls PowerPC code through the descriptor d: the parameters are on the stack above args_at (or in registers) as the
   procedure information says, and the call is made as a Mach-O caller makes it. Sets *popped to the bytes of parameters that the
   routine removes, and puts the result where the convention says. Returns 0 with mm->message. */
static int call_powerpc(struct cfm_mm68k *mm, uint32_t thunk, uint32_t proc_info, struct cfm_m68k_cpu *cpu, uint32_t args_at,
	uint32_t *popped)
{
	struct cfm_procinfo info;
	struct engine_left left;
	uint32_t words[CFM_INVOKE_ARGS] = { 0 }, r3;
	unsigned i;

	if (cfm_procinfo_decode(proc_info, &info) != CFM_MM_OK)
		return fail(mm, "the procedure information 0x%x of a PowerPC routine called from 68K code is not one that is served%.0u", proc_info, 0);
	if (info.count > CFM_INVOKE_ARGS)
		return fail(mm, "a PowerPC routine called from 68K code takes at most %u parameters, not %u", CFM_INVOKE_ARGS, info.count);
	*popped = 0;
	switch (info.convention) {
	case CFM_CONV_PASCAL:
	case CFM_CONV_C:
	case CFM_CONV_THINK_C:
		if (!cfm_mm_read_stack_args(rd_cb, mm, args_at, &info, words, popped))
			return fail(mm, "the parameters of a call from 68K code are not readable at 0x%08x%.0u", args_at, 0);
		break;
	case CFM_CONV_REGISTER:
		for (i = 0; i < info.count; i++)
			words[i] = narrow(*cpu_reg(cpu, info.reg[i]), info.size[i]);
		break;
	default:
		return fail(mm, "procedure information 0x%x is not a convention that the 68K side serves%.0u", info.convention, 0);
	}
	if (cfm_trace_flags() & CFM_TRACE_CALLS)
		cfm_trace_log("mixedmode 68k->ppc 0x%08x(0x%x, 0x%x, 0x%x, 0x%x, 0x%x, 0x%x, 0x%x, 0x%x) procInfo 0x%x", thunk, words[0], words[1],
			words[2], words[3], words[4], words[5], words[6], words[7], proc_info);
	pull_res_load(mm);
	left = let_go(mm);
	r3 = mm->config.call(mm->config.call_ctx, thunk, words);
	take_back(mm, &left);
	push_res_load(mm);
	if (cfm_trace_flags() & CFM_TRACE_CALLS)
		cfm_trace_log("mixedmode 68k->ppc 0x%08x = 0x%x", thunk, r3);
	r3 = narrow(r3, info.result_size);
	if (info.result_size == 0)
		return 1;
	switch (info.convention) {
	case CFM_CONV_PASCAL: {
		uint32_t at = args_at + *popped;

		if (info.result_size == 1 ? !wr(mm, at + slot_value_offset(1), 1, r3) : !wr(mm, at, info.result_size, r3))
			return fail(mm, "the result of a call from 68K code cannot be stored at 0x%08x%.0u", at, 0);
		break;
	}
	case CFM_CONV_REGISTER:
		*cpu_reg(cpu, info.result_reg) = r3;
		break;
	default:
		cpu->d[0] = r3;
		break;
	}
	return 1;
}

/* The stack and the flow after a call that the 68K made with an exception or a JSR: the return address, the SR to run with, and the
   bytes of parameters to remove */
struct resume {
	uint32_t pc;
	uint16_t sr;
};

static void finish(struct cfm_m68k_cpu *cpu, uint32_t args_at, uint32_t popped, const struct resume *r)
{
	cpu->a[7] = args_at + popped;
	cpu->pc = r->pc;
	cpu->sr = r->sr;
}

/* The Toolbox's answer to a trap word: the trap, the stub address of which is the table's default, or NULL for a patched slot */
static int is_own_stub(struct cfm_mm68k *mm, uint32_t entry)
{
	return mm->config.tb != NULL && classic_tb_trap_of_address(mm->config.tb, entry) != NULL;
}

static int is_unimplemented(struct cfm_mm68k *mm, uint32_t entry)
{
	return mm->config.tb != NULL && mm->config.tb->traps_built && entry == mm->config.tb->trap_base;
}

/* The Multiversal name of a trap word, for the trace */
static const char *trap_name(uint16_t word, const uint32_t d[8])
{
	size_t count = 0, i;
	const char *dispatched = classic_trapcall_name(word, d);

	if (dispatched != NULL)
		return dispatched;
	const struct classic_tb_trap *list = classic_trap_list(&count);
	int toolbox = (word & 0x0800u) != 0;
	unsigned index = toolbox ? (word & 0x3FFu) : (word & 0xFFu);

	for (i = 0; list != NULL && i < count; i++)
		if (list[i].toolbox == toolbox && list[i].index == index)
			return list[i].name;
	return "?";
}

/* A trap that the host serves natively. word is the trap word, args_at where the Pascal parameters start */
static int serve_native_trap(struct cfm_mm68k *mm, uint16_t word, struct cfm_m68k_cpu *cpu, uint32_t args_at, uint32_t *popped)
{
	struct engine_left left;
	int served;
	char why[200];
	uint32_t task;
	const char *name = trap_name(word, cpu->d);   /* named by the registers as they are on entry: D0 holds the result afterwards */

	*popped = 0;
	/* the Trap Manager's own calls are the table's: GetTrapAddress and SetTrapAddress, with the trap in D0 and the address in A0 (the
	   numbers and tables as Classic/classic_trapaddr.c has them: IM-TM pp. 8-25 to 8-33) */
	if (mm->config.tb != NULL && ((word & ~0x0600u) == (GET_TRAP_ADDRESS & ~0x0600u) || (word & ~0x0600u) == (SET_TRAP_ADDRESS & ~0x0600u))) {
		int get = (word & ~0x0600u) == (GET_TRAP_ADDRESS & ~0x0600u), kind;
		uint32_t number;

		if ((word & 0x0600u) == 0x0400u)
			return fail(mm, "trap word 0x%04x: bit 10 without bit 9 names no trap table%.0u", word, 0);
		if ((word & 0x0200u) != 0) {
			kind = (word & 0x0400u) != 0;
			number = cpu->d[0] & (kind ? 0x3FFu : 0xFFu);
		} else {
			number = cpu->d[0] & 0x1FFu;
			kind = !(number <= 0x4F || number == 0x54 || number == 0x57);
		}
		if (get)
			cpu->a[0] = classic_tb_get_trap_address(mm->config.tb, (uint16_t)number, kind);
		else
			classic_tb_set_trap_address(mm->config.tb, cpu->a[0], (uint16_t)number, kind);
		cpu->d[0] = 0;
		return 1;
	}
	if (mm->config.trap == NULL)
		return fail(mm, "68K code executed the trap 0x%04x, and this host serves no traps%.0u", word, 0);
	why[0] = 0;
	task = cpu->a[0];
	if (cfm_trace_flags() & CFM_TRACE_TRAPS)
		cfm_trace_log("trap 0x%04x %s(d0=0x%x d1=0x%x d2=0x%x a0=0x%x a1=0x%x sp=0x%x pc=0x%x)", word, name, cpu->d[0], cpu->d[1],
			cpu->d[2], cpu->a[0], cpu->a[1], cpu->a[7], cpu->pc);
	pull_res_load(mm);
	left = let_go(mm);
	served = mm->config.trap(mm->config.trap_ctx, word, cpu->d, cpu->a, args_at, popped, why, sizeof why);
	take_back(mm, &left);
	push_res_load(mm);
	if (!served) {
		snprintf(mm->message, sizeof mm->message, "%s", why[0] != 0 ? why : "a trap could not be served");
		if (cfm_trace_flags() & CFM_TRACE_TRAPS)
			cfm_trace_log("trap 0x%04x %s stopped: %s", word, name, mm->message);
		return 0;
	}
	if (cfm_trace_flags() & CFM_TRACE_TRAPS)
		cfm_trace_log("trap 0x%04x %s = d0=0x%x a0=0x%x", word, name, cpu->d[0], cpu->a[0]);
	note_vbl_task(mm, word, task);
	return 1;
}

/* The condition codes of an OS trap's return: TST.W D0 (N and Z from the low word, V and C cleared, X as it was) */
static uint16_t after_os_trap(uint16_t sr, uint32_t d0)
{
	uint16_t ccr = (uint16_t)(sr & SR_X);

	if ((d0 & 0xFFFFu) == 0)
		ccr |= SR_Z;
	if ((d0 & 0x8000u) != 0)
		ccr |= SR_N;
	return (uint16_t)((sr & ~SR_CCR) | ccr);
}

/* 68K code jumps or calls to address `target`, with the return address already on the stack, from a trap that was patched: enter it as
   the trap dispatcher does. A Toolbox trap is entered with the return address on top of the parameters; an OS trap is called, with
   D1 the trap word, and the registers the dispatcher promises restored afterwards. */
static int enter_patched(struct cfm_mm68k *mm, uint16_t word, uint32_t entry, struct cfm_m68k_cpu *cpu, uint32_t sp_after_frame,
	const struct resume *back, int autopop)
{
	struct cfm_m68k_error e;

	if ((word & TRAP_TOOLBOX) != 0) {
		uint32_t sp = sp_after_frame;

		if (!autopop) {
			sp -= 4;
			if (!wr(mm, sp, 4, back->pc))
				return fail(mm, "the stack of 68K code at 0x%08x cannot be written%.0u", sp, 0);
		}
		cpu->a[7] = sp;
		cpu->pc = entry;
		cpu->sr = back->sr;
		return 1;
	} else {
		struct cfm_m68k_cpu inner = *cpu;
		uint32_t sp = sp_after_frame;

		inner.d[1] = word;
		inner.d[2] = 4u * (word & 0xFFu);
		inner.a[2] = entry;
		sp -= 4;
		if (!wr(mm, sp, 4, cfm_m68k_return_address(&mm->m)))
			return fail(mm, "the stack of 68K code at 0x%08x cannot be written%.0u", sp, 0);
		inner.a[7] = sp;
		inner.pc = entry;
		inner.sr = back->sr | SR_SUPERVISOR;
		if (cfm_m68k_exec(&mm->m, &inner, &e) != CFM_M68K_OK) {
			cfm_m68k_error_message(&e, mm->message, sizeof mm->message);
			return 0;
		}
		/* IM-TM: the dispatcher restores D1, D2, A1 and A2, and A0 if bit 8 of the trap word is clear; D0 and the rest are the routine's */
		inner.d[1] = cpu->d[1];
		inner.d[2] = cpu->d[2];
		inner.a[1] = cpu->a[1];
		inner.a[2] = cpu->a[2];
		if ((word & TRAP_RETURNS_A0) == 0)
			inner.a[0] = cpu->a[0];
		*cpu = inner;
		cpu->a[7] = sp_after_frame;
		cpu->pc = back->pc;
		cpu->sr = after_os_trap(back->sr, cpu->d[0]);
		return 1;
	}
}

static int exception_frame(const struct cfm_mm68k *mm)
{
	return mm->config.model == M68K_MODEL_68000 ? FRAME_68000 : FRAME_68010;
}

/* The main symbol of the PowerPC fragment at container, which a static descriptor with kFragmentNeedsPreparing names. Its initialization
   routine is the program's own code, and may call 68K code. */
static int prepare_fragment(struct cfm_mm68k *mm, uint32_t container, uint32_t *vector)
{
	struct engine_left left;
	const char *why;

	if (mm->config.prepare == NULL)
		return fail(mm, "the routine descriptor of the fragment at 0x%08x needs it prepared%.0u", container, 0);
	pull_res_load(mm);
	left = let_go(mm);
	why = mm->config.prepare(mm->config.prepare_ctx, container, vector);
	take_back(mm, &left);
	push_res_load(mm);
	if (why == NULL)
		return 1;
	snprintf(mm->message, sizeof mm->message, "%s", why);
	return 0;
}

/* A descriptor reached by a JSR or JMP, or by a jump from the trap table: the thunk of cfm_upp.h or cfm_mm68k_new_descriptor, or a
   RoutineDescriptor record. pc is its address; the return address is on top of the 68K stack once the exception frame is gone (sp_after_frame).
   A 68K routine is entered; a PowerPC one called, and the 68K code goes on at the return address with the stack as the convention leaves it. */
static int enter_descriptor(struct cfm_mm68k *mm, uint32_t upp, const struct cfm_mm68k_desc *d, struct cfm_m68k_cpu *cpu,
	uint32_t sp_after_frame, uint16_t sr)
{
	uint32_t ret, popped = 0;

	if (d->isa == CFM_ISA_M68K) {
		cpu->a[7] = sp_after_frame;
		cpu->pc = d->proc;
		cpu->sr = sr;
		return 1;
	}
	if (!rd(mm, sp_after_frame, 4, &ret))
		return fail(mm, "the stack of 68K code at 0x%08x is not readable%.0u", sp_after_frame, 0);
	{
		uint32_t thunk = upp, vector = d->proc;

		if (d->thunk == upp && find_desc(mm, upp) == NULL) {
			if (d->needs_preparing && !prepare_fragment(mm, d->proc, &vector))
				return 0;
			/* a RoutineDescriptor record's routine is a transition vector: it is called through its thunk */
			if (!cfm_upp_thunk(mm->config.upp, vector, &thunk))
				return fail(mm, "no memory for the thunk of the PowerPC routine at 0x%08x%.0u", vector, 0);
		}
		if (!call_powerpc(mm, thunk, d->proc_info, cpu, sp_after_frame + 4, &popped))
			return 0;
	}
	cpu->a[7] = sp_after_frame + 4 + popped;
	cpu->pc = ret;
	cpu->sr = sr;
	return 1;
}

/* The SANE packages, _Pack4 (FP68K), _Pack5 (Elems68K) and _Pack7 (DecStr68K), are the engine's own: the stub of the trap, at entry,
   is bound to it. 0 when word is another trap or the engine can't serve it. */
static int engine_package(struct cfm_mm68k *mm, uint16_t word, uint32_t entry)
{
	uint32_t n = (entry - cfm_m68k_native_address(&mm->m, 0)) / 2;

	switch (word & ~TRAP_AUTOPOP) {
	case 0xA9EB: return m68k_set_stub(mm->m.ctx, n, M68K_STUB_PACK4) != 0;
	case 0xA9EC: return m68k_set_stub(mm->m.ctx, n, M68K_STUB_PACK5) != 0;
	case 0xA9EE: return m68k_set_stub(mm->m.ctx, n, M68K_STUB_PACK7) != 0;
	}
	return 0;
}

/* The line 1010 exception: a trap word, a routine descriptor, or the thunk of one */
static int serve_line_a(struct cfm_mm68k *mm, struct cfm_m68k_cpu *cpu)
{
	uint32_t fsize = (uint32_t)exception_frame(mm), sp = cpu->a[7], pc, sr;
	struct resume back;
	uint16_t word;
	struct cfm_mm68k_desc d;

	if (!rd(mm, sp, 2, &sr) || !rd(mm, sp + 2, 4, &pc))
		return fail(mm, "the exception frame of a trap at 0x%08x is not readable%.0u", sp, 0);
	if (!read_pc_word(mm, pc, &word))
		return fail(mm, "the trap word at 0x%08x is not readable%.0u", pc, 0);
	back.pc = pc + 2;
	back.sr = (uint16_t)sr;
	sp += fsize;
	/* a routine descriptor that the 68K code calls: it is the "trap" 0xAAFE (or the marker of a thunk) at the address it jumped to */
	if (word == CFM_RD_TRAP_WORD || find_desc(mm, pc) != NULL) {
		if (!resolve_upp(mm, pc, CFM_ISA_M68K, &d))
			return fail(mm, "68K code called a routine descriptor at 0x%08x that has no routine record%.0u", pc, 0);
		return enter_descriptor(mm, pc, &d, cpu, sp, (uint16_t)sr);
	}
	if (mm->config.tb == NULL || !mm->config.tb->traps_built)
		return fail(mm, "68K code executed the trap 0x%04x, and this process has no trap tables%.0u", word, 0);
	{
		int toolbox = (word & TRAP_TOOLBOX) != 0;
		uint32_t entry = classic_tb_get_trap_address(mm->config.tb, word, toolbox);
		int autopop = toolbox && (word & TRAP_AUTOPOP) != 0;

		if (is_own_stub(mm, entry) && engine_package(mm, word, entry))
			return enter_patched(mm, word, entry, cpu, sp, &back, autopop);
		if (is_own_stub(mm, entry) || is_unimplemented(mm, entry)) {
			uint32_t popped = 0;

			if (word == UNIMPLEMENTED_WORD)
				return fail(mm, "68K code executed _Unimplemented (0x%04x), the trap of a routine that this system does not have%.0u", word, 0);
			/* the trap, as the Toolbox serves it: the 68K registers change in cpu, and the stack and the flow as the dispatcher leaves them.
			   A slot that answers the address of _Unimplemented is tried too: the calls that the trap list does not name (a selector-dispatched
			   trap that the trap call knows) are served there, and the rest end with its message */
			if (!serve_native_trap(mm, word, cpu, sp, &popped))
				return 0;
			finish(cpu, sp, popped, &back);
			if (!toolbox)
				cpu->sr = after_os_trap(back.sr, cpu->d[0]);
			return 1;
		}
		/* a routine that a program patched in: its own code, or a descriptor */
		return enter_patched(mm, word, entry, cpu, sp, &back, autopop);
	}
}

/* The native stub of a trap, reached by a JSR or JMP to the address that GetTrapAddress gave: the return address is on the stack */
static int serve_trap_stub(struct cfm_mm68k *mm, uint32_t stub_address, struct cfm_m68k_cpu *cpu)
{
	uint32_t ret, sp = cpu->a[7], popped = 0;
	const struct classic_tb_trap *t;
	uint16_t word;

	if (!rd(mm, sp, 4, &ret))
		return fail(mm, "the return address of a call of a trap at 0x%08x is not readable%.0u", sp, 0);
	if (mm->config.tb == NULL || (t = classic_tb_trap_of_address(mm->config.tb, stub_address)) == NULL)
		return fail(mm, "68K code called the native routine at 0x%08x, which is not a trap of this system%.0u", stub_address, 0);
	word = (uint16_t)(t->toolbox ? 0xA800u | t->index : 0xA000u | (cpu->d[1] & 0x0600u) | t->index);
	if (!serve_native_trap(mm, word, cpu, sp + 4, &popped))
		return 0;
	cpu->a[7] = sp + 4 + popped;
	cpu->pc = ret;
	if (!t->toolbox)
		cpu->sr = after_os_trap(cpu->sr, cpu->d[0]);
	return 1;
}

static const char *vector_text(uint32_t v)
{
	switch (v) {
	case 2: return "a bus error";
	case 3: return "an address error";
	case 4: return "an illegal instruction";
	case 5: return "a division by zero";
	case 6: return "CHK";
	case 7: return "TRAPcc";
	case 8: return "a privilege violation";
	case 9: return "trace";
	case 11: return "a line 1111 instruction";
	}
	return v >= 32 && v < 48 ? "TRAP #n" : "an exception";
}

static int serve(void *ctx, struct cfm_m68k *m, uint32_t stub, struct cfm_m68k_cpu *cpu, const char **why)
{
	struct cfm_mm68k *mm = ctx;
	int ok;

	(void)m;
	mm->serving[mm->m.depth - 1] = *cpu;
	mm->message[0] = 0;
	if (stub == VECTOR_LINE_A) {
		ok = serve_line_a(mm, cpu);
	} else if (stub < CFM_M68K_FIRST_NATIVE) {
		uint32_t pc = 0;

		rd(mm, cpu->a[7] + 2, 4, &pc);
		snprintf(mm->message, sizeof mm->message, "68K code at 0x%08x raised %s (exception vector %u)", (unsigned)pc, vector_text(stub),
			(unsigned)stub);
		ok = 0;
	} else {
		ok = serve_trap_stub(mm, cfm_m68k_native_address(&mm->m, stub), cpu);
	}
	if (!ok) {
		*why = mm->message[0] != 0 ? mm->message : "a native routine of the 68K engine could not be served";
		return CFM_M68K_SERVE_STOP;
	}
	return CFM_M68K_SERVE_RESUME;
}

/* ---- the table of the bridge ---- */

static int op_new_descriptor(void *ctx, uint32_t proc, uint32_t proc_info, uint32_t *descriptor)
{
	return cfm_mm68k_new_descriptor(ctx, proc, proc_info, descriptor);
}

static int op_is_68k(void *ctx, uint32_t upp)
{
	return cfm_mm68k_is_68k(ctx, upp);
}

static int op_is_68k_task(void *ctx, uint32_t task)
{
	return cfm_mm68k_owns_task(ctx, task);
}

static const char *op_call_code(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, uint32_t *result)
{
	return cfm_mm68k_call_code(ctx, proc, proc_info, args, result);
}

static int op_note_powerpc(void *ctx, uint32_t thunk, uint32_t vector, uint32_t proc_info)
{
	return cfm_mm68k_note_powerpc(ctx, thunk, vector, proc_info);
}

static const char *op_call_direct(void *ctx, const uint32_t regs[CFM_INVOKE_ARGS], uint32_t *result)
{
	return cfm_mm68k_call_direct(ctx, regs, result);
}

static const char *op_call(void *ctx, uint32_t upp, uint32_t proc_info, const uint32_t *args, uint32_t *result)
{
	return cfm_mm68k_call(ctx, upp, proc_info, args, result);
}

void cfm_mm68k_ops(struct cfm_mm68k *mm, struct cfm_mm68k_ops *ops)
{
	ops->ctx = mm;
	ops->new_descriptor = op_new_descriptor;
	ops->is_68k = op_is_68k;
	ops->note_powerpc = op_note_powerpc;
	ops->call = op_call;
	ops->call_direct = op_call_direct;
	ops->is_68k_task = op_is_68k_task;
	ops->call_code = op_call_code;
}
