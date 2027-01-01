#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_dlsym32.h"
#include "emu_bridge.h"
#include "emu_syscall_shared.h"
#include "emu_guest_alloc32.h"
#include "emu_hostobj32.h"
#include "emu_hostlib32.h"
#include "emu_lowheap32.h"
#include "emu_x11_layout.h"
#include "emu_x11_thunks.h"
#include "emu_stub32.h"
#include <dlfcn.h>
#include <elf.h>
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define DLSYM32_STUB_SIZE EMU_STUB32_SIZE

struct dlsym32_slot {
	void* target;
	char* name;
	const char* sig;
	emu_dlsym32_thunk_fn thunk;
	// a function described in a host-library description (emu_hostlib.h), called through emu_hostlib32_call
	const struct emu_hl_library* hl_lib;
	uint16_t hl_type;
	const struct emu_hl_ann* hl_anns;
	size_t hl_nanns;
};
struct intern_slot { uint64_t hash; uint32_t len, guest_addr; char* host_str; };

static pthread_mutex_t g_dlsym32_mutex = PTHREAD_MUTEX_INITIALIZER;
static uint8_t* g_dlsym32_stubs;
static struct dlsym32_slot g_dlsym32_slots[DARLING_EMU_DLSYM_MAX_SLOTS];
static uint32_t g_dlsym32_count;
static pthread_mutex_t g_intern_mutex = PTHREAD_MUTEX_INITIALIZER;
static struct intern_slot* g_intern_list;
static size_t g_intern_cap, g_intern_count, g_intern_rem;
static uint8_t* g_intern_cur;

void emu_dlsym32_fork_lock(void)
{
	pthread_mutex_lock(&g_dlsym32_mutex);
	pthread_mutex_lock(&g_intern_mutex);
}

void emu_dlsym32_fork_reset(void)
{
	pthread_mutex_init(&g_intern_mutex, NULL);
	pthread_mutex_init(&g_dlsym32_mutex, NULL);
}

void emu_dlsym32_fork_unlock(bool is_child)
{
	if (is_child) {
		emu_dlsym32_fork_reset();
	} else {
		pthread_mutex_unlock(&g_intern_mutex);
		pthread_mutex_unlock(&g_dlsym32_mutex);
	}
}

static bool ensure_stub_pool_locked(void)
{
	if (g_dlsym32_stubs)
		return true;
	const size_t page = (size_t)sysconf(_SC_PAGESIZE);
	const size_t needed = (size_t)DARLING_EMU_DLSYM_MAX_SLOTS * DLSYM32_STUB_SIZE;
	const size_t area_sz = (needed + page - 1u) & ~(page - 1u);
	uint8_t* base = emu_guest32_host_mmap(NULL, area_sz, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (base == MAP_FAILED)
		return false;
	// the stubs are code of the guest's architecture (emu_hostlib32_set_guest says which, before the guest runs)
	const bool ppc = emu_hostlib32_guest_abi() == EMU_HL_ABI_PPC32;
	for (uint32_t i = 0; i < DARLING_EMU_DLSYM_MAX_SLOTS; i++) {
		if (ppc)
			emu_write_stub_ppc(base + (size_t)i * DLSYM32_STUB_SIZE, DARLING_EMU_DLSYM_SYSCALL_BASE + i);
		else
			emu_write_stub32(base + (size_t)i * DLSYM32_STUB_SIZE, DARLING_EMU_DLSYM_SYSCALL_BASE + i);
	}
	if (mprotect(base, area_sz, PROT_READ | PROT_EXEC) != 0) {
		(void)emu_guest32_host_munmap(base, area_sz);
		return false;
	}
	__builtin___clear_cache((char*)base, (char*)base + area_sz);
	emu_protect_code_range((uint64_t)(uintptr_t)base, area_sz, PROT_READ | PROT_EXEC);
	g_dlsym32_stubs = base;
	return true;
}

static uint32_t wrap_func_with_sig(void* sym_addr, const char* sym_name, const char* sig, emu_dlsym32_thunk_fn thunk,
	char* err_out, size_t err_cap);
static uint32_t wrap_slot(const struct dlsym32_slot* want, char* err_out, size_t err_cap);

// Functions of the signature table whose pointer arguments (p) all point to bytes (a name) or are not dereferenced at
// all, which read the same in either byte order. A function whose pointer arguments are only bytes should say so in
// its signature (s) instead of being listed here.
static bool pointers_are_bytes(const char* name)
{
	// free and realloc only hand back the address of a block the host allocator gave out; they never look into it.
	static const char* const names[] = { "eglGetProcAddress", "glXGetProcAddress", "glXGetProcAddressARB", "free",
		"realloc" };
	for (size_t i = 0; name && i < sizeof(names) / sizeof(names[0]); i++)
		if (strcmp(name, names[i]) == 0)
			return true;
	return false;
}

uint32_t emu_dlsym32_wrap(void* sym_addr, const char* sym_name, char* err_out, size_t err_cap)
{
	if (err_out && err_cap)
		err_out[0] = '\0';
	// The X11 thunks of emu_x11_thunks.c give a guest a Display without the host heap below 4 GiB, and report the
	// extensions they cannot bridge as absent; with that heap, the X11 libraries are called through their descriptions.
	const struct emu_dlsym32_thunk* row = emu_lowheap32_enabled() ? NULL : emu_x11_thunk_find(sym_name);
	if (!row)
		row = emu_hostlib32_thunk_find(sym_name);
	// A GL thunk's slot also has the function's signature, by which a frontend that passes floating-point arguments
	// in their own registers (ppc) lays the arguments out for the thunk
	const char* row_sig = NULL;
	if (!row && (row = emu_dlsym32_gl_thunk_find(sym_name)) != NULL)
		row_sig = emu_dlsym32_lookup_sig(sym_name);
	if (row && row->needs_host && !sym_addr) {
		dprintf(2, "[mldr/emu32] i386 dlsym function %s has no host function: refusing\n", sym_name);
		if (err_out && err_cap)
			snprintf(err_out, err_cap, "host function %s not found", sym_name);
		return 0;
	}
	if (row)
		return wrap_func_with_sig(sym_addr, sym_name, row_sig, row->fn, err_out, err_cap);
	if (!sym_addr)
		return 0;

	Dl_info info;
	const Elf64_Sym* elf_sym = NULL;
	if (dladdr1(sym_addr, &info, (void**)&elf_sym, RTLD_DL_SYMENT) != 0 && elf_sym != NULL) {
		const unsigned char st_type = ELF64_ST_TYPE(elf_sym->st_info);
		if (st_type == STT_OBJECT || st_type == STT_COMMON || st_type == STT_TLS) {
			if (emu_hostlib32_guest_abi() == EMU_HL_ABI_PPC32) {
				// the host's data is in its own byte order, not the guest's
				const char* label = sym_name ? sym_name : "(unnamed)";
				dprintf(2, "[mldr/emu32] ppc dlsym data symbol %s: host data cannot be shared: refusing\n", label);
				if (err_out && err_cap)
					snprintf(err_out, err_cap, "host data symbol %s cannot be used by ppc code", label);
				return 0;
			}
			if ((uintptr_t)sym_addr < EMU_GUEST32_TOP)
				return (uint32_t)(uintptr_t)sym_addr;
			const char* label = sym_name ? sym_name : "(unnamed)";
			dprintf(2, "[mldr/emu32] i386 dlsym data symbol %s at %p is >= 4 GiB: refusing\n", label, sym_addr);
			if (err_out && err_cap)
				snprintf(err_out, err_cap, "host data symbol %s is above 4 GiB", label);
			return 0;
		}
	}

	const char* sig = emu_dlsym32_lookup_sig(sym_name);
	const struct emu_hl_library* hl_lib = NULL;
	const struct emu_hl_func* hl_fn = sig ? NULL : emu_hl_find_provider(sym_name, sym_addr, &hl_lib);
	if (hl_fn) {
		const char* why = emu_hostlib32_unsupported(hl_lib, hl_fn->type);
		if (why) {
			dprintf(2, "[mldr/emu32] i386 dlsym function %s cannot be bridged (%s): refusing\n", sym_name, why);
			if (err_out && err_cap)
				snprintf(err_out, err_cap, "host function %s cannot be called from i386 code (%s)", sym_name, why);
			return 0;
		}
		return emu_dlsym32_wrap_typed(sym_addr, sym_name, hl_lib, hl_fn->type, &hl_lib->anns[hl_fn->ann_first],
			hl_fn->ann_count);
	}
	if (sig && emu_hostlib32_guest_abi() == EMU_HL_ABI_PPC32 && strpbrk(sig + 2, "pD") != NULL &&
	    !pointers_are_bytes(sym_name)) {
		// what a pointer of a signature points to is not known, so it cannot be converted to the guest's byte order
		const char* label = (sym_name && sym_name[0]) ? sym_name : "(unnamed)";
		dprintf(2, "[mldr/emu32] ppc dlsym function %s has pointer arguments of unknown types: refusing\n", label);
		if (err_out && err_cap)
			snprintf(err_out, err_cap, "host function %s cannot be called from ppc code (pointer arguments)", label);
		return 0;
	}
	if (!sig) {
		const char* label = (sym_name && sym_name[0]) ? sym_name : "(unnamed)";
		dprintf(2, "[mldr/emu32] i386 dlsym function %s has no ABI signature: refusing\n", label);
		if (err_out && err_cap)
			snprintf(err_out, err_cap, "host function %s has no i386 ABI signature", label);
		return 0;
	}
	return wrap_func_with_sig(sym_addr, sym_name, sig, NULL, err_out, err_cap);
}

static uint32_t wrap_func_with_sig(void* sym_addr, const char* sym_name, const char* sig, emu_dlsym32_thunk_fn thunk,
	char* err_out, size_t err_cap)
{
	if (!thunk && (!sym_addr || !sig))
		return 0;
	const struct dlsym32_slot want = { .target = sym_addr, .name = (char*)(sym_name ? sym_name : ""), .sig = sig,
		.thunk = thunk };
	return wrap_slot(&want, err_out, err_cap);
}

uint32_t emu_dlsym32_wrap_typed(void* fn, const char* name, const struct emu_hl_library* lib, uint16_t fn_type,
	const struct emu_hl_ann* anns, size_t nanns)
{
	if (!fn || !lib)
		return 0;
	const struct dlsym32_slot want = { .target = fn, .name = (char*)(name ? name : ""), .hl_lib = lib,
		.hl_type = fn_type, .hl_anns = anns, .hl_nanns = nanns };
	return wrap_slot(&want, NULL, 0);
}

bool emu_dlsym32_slot_info(uint32_t slot, struct emu_dlsym32_slot_info* out)
{
	bool found = false;
	pthread_mutex_lock(&g_dlsym32_mutex);
	if (slot < g_dlsym32_count) {
		const struct dlsym32_slot* s = &g_dlsym32_slots[slot];
		out->name = s->name;
		out->hl_lib = s->thunk ? NULL : s->hl_lib;
		out->hl_type = s->hl_type;
		out->sig = s->thunk ? NULL : s->sig;
		found = true;
	}
	pthread_mutex_unlock(&g_dlsym32_mutex);
	return found;
}

void* emu_dlsym32_stub_target(uint32_t addr)
{
	void* target = NULL;
	pthread_mutex_lock(&g_dlsym32_mutex);
	const uintptr_t off = (uintptr_t)addr - (uintptr_t)g_dlsym32_stubs;
	if (g_dlsym32_stubs && off % DLSYM32_STUB_SIZE == 0 && off / DLSYM32_STUB_SIZE < g_dlsym32_count)
		target = g_dlsym32_slots[off / DLSYM32_STUB_SIZE].target;
	pthread_mutex_unlock(&g_dlsym32_mutex);
	return target;
}

static uint32_t wrap_slot(const struct dlsym32_slot* want, char* err_out, size_t err_cap)
{
	const char* label = want->name;
	void* const sym_addr = want->target;
	const char* const sig = want->sig;
	const emu_dlsym32_thunk_fn thunk = want->thunk;
	pthread_mutex_lock(&g_dlsym32_mutex);
	if (!ensure_stub_pool_locked()) {
		pthread_mutex_unlock(&g_dlsym32_mutex);
		if (err_out && err_cap)
			snprintf(err_out, err_cap, "cannot allocate <4 GiB dlsym stub pool");
		return 0;
	}
	for (uint32_t i = 0; i < g_dlsym32_count; i++) {
		const struct dlsym32_slot* s = &g_dlsym32_slots[i];
		if (s->target == sym_addr && s->thunk == thunk && s->hl_lib == want->hl_lib && s->hl_type == want->hl_type &&
		    strcmp(s->name, label) == 0 && (thunk || want->hl_lib || strcmp(s->sig, sig) == 0)) {
			const uint32_t stub = (uint32_t)((uintptr_t)g_dlsym32_stubs + (size_t)i * DLSYM32_STUB_SIZE);
			pthread_mutex_unlock(&g_dlsym32_mutex);
			return stub;
		}
	}
	if (g_dlsym32_count >= DARLING_EMU_DLSYM_MAX_SLOTS) {
		pthread_mutex_unlock(&g_dlsym32_mutex);
		dprintf(2, "[mldr/emu32] i386 dlsym stub pool exhausted (%u slots)\n", DARLING_EMU_DLSYM_MAX_SLOTS);
		if (err_out && err_cap)
			snprintf(err_out, err_cap, "i386 dlsym stub pool exhausted");
		return 0;
	}
	char* dup = strdup(label);
	if (!dup) {
		pthread_mutex_unlock(&g_dlsym32_mutex);
		if (err_out && err_cap)
			snprintf(err_out, err_cap, "out of memory recording symbol %s", label);
		return 0;
	}
	const uint32_t slot = g_dlsym32_count;
	g_dlsym32_slots[slot] = *want;
	g_dlsym32_slots[slot].name = dup;
	// published last: emu_dlsym32_dispatch() reads the slots below the count without the mutex, and they never change
	__atomic_store_n(&g_dlsym32_count, slot + 1, __ATOMIC_RELEASE);
	const uint32_t stub = (uint32_t)((uintptr_t)g_dlsym32_stubs + (size_t)slot * DLSYM32_STUB_SIZE);
	pthread_mutex_unlock(&g_dlsym32_mutex);
	return stub;
}

static uint32_t wrap_proc_cb(void* host_sym, const char* sym_name, const char* sig)
{
	return wrap_func_with_sig(host_sym, sym_name, sig, NULL, NULL, 0);
}

// `D` (an argument only, at most one): the guest address of a Display shadow, passed to the host as its Display*; the
// shadow's request field is refreshed after the call.
bool emu_dlsym32_sig_valid(const char* sig)
{
	if (!sig || !sig[0] || sig[1] != ':')
		return false;
	if (sig[0] == 'P')
		return sig[2] == 'p' && sig[3] == '\0';
	if (strchr("vbiuLUpqfdS", sig[0]) == NULL)
		return false;
	size_t n = 0, displays = 0;
	for (const char* p = sig + 2; *p; p++, n++) {
		displays += *p == 'D';
		if (n >= EMU_DLSYM32_MAX_ARGS || strchr("biuLUpsqfdD", *p) == NULL || displays > 1)
			return false;
	}
	return true;
}

int emu_dlsym32_copy_cstr(uint32_t addr, char* dst, size_t cap)
{
	if (dst && cap)
		dst[0] = '\0';
	if (!addr || !cap)
		return -EFAULT;
	for (size_t copied = 0; copied < cap;) {
		const uint64_t pos = (uint64_t)addr + copied;
		if (pos >= EMU_GUEST32_TOP) { dst[0] = '\0'; return -EFAULT; }
		size_t chunk = cap - copied;
		const size_t to_page = 4096u - (size_t)(pos & 4095u);
		if (chunk > to_page) chunk = to_page;
		if (chunk > EMU_GUEST32_TOP - pos) chunk = (size_t)(EMU_GUEST32_TOP - pos);
		if (emu_copy_from_guest(dst + copied, (const void*)(uintptr_t)pos, chunk) != 0) { dst[0] = '\0'; return -EFAULT; }
		if (memchr(dst + copied, '\0', chunk) != NULL)
			return 0;
		copied += chunk;
	}
	dst[0] = '\0';
	return -ENAMETOOLONG;
}

int emu_dlsym32_intern_string(const char* s, uint32_t* out_addr)
{
	if (!s) { *out_addr = 0; return 0; }
	const size_t len = strlen(s);
	if (len >= EMU_GUEST32_TOP - 1u)
		return -EOVERFLOW;
	uint64_t h = 14695981039346656037ULL;
	for (size_t i = 0; i < len; i++)
		h = (h ^ (uint8_t)s[i]) * 1099511628211ULL;

	pthread_mutex_lock(&g_intern_mutex);
	for (size_t i = 0; i < g_intern_count; i++) {
		if (g_intern_list[i].hash == h && g_intern_list[i].len == len &&
		    memcmp(g_intern_list[i].host_str, s, len + 1u) == 0) {
			*out_addr = g_intern_list[i].guest_addr;
			pthread_mutex_unlock(&g_intern_mutex);
			return 0;
		}
	}
	if (g_intern_count == g_intern_cap) {
		const size_t ncap = g_intern_cap ? g_intern_cap * 2u : 64u;
		struct intern_slot* nlist = realloc(g_intern_list, ncap * sizeof(*nlist));
		if (!nlist) { pthread_mutex_unlock(&g_intern_mutex); return -ENOMEM; }
		g_intern_list = nlist;
		g_intern_cap = ncap;
	}
	char* hcopy = strdup(s);
	if (!hcopy) { pthread_mutex_unlock(&g_intern_mutex); return -ENOMEM; }
	const size_t need = len + 1u;
	uint32_t addr;
	if (need <= g_intern_rem && emu_copy_to_guest(g_intern_cur, s, need) == 0) {
		addr = (uint32_t)(uintptr_t)g_intern_cur;
		g_intern_cur += need;
		g_intern_rem -= need;
	} else {
		const size_t page = (size_t)sysconf(_SC_PAGESIZE);
		const size_t map_sz = ((need > 65536u ? need : 65536u) + page - 1u) & ~(page - 1u);
		void* mapped = emu_guest32_host_mmap(NULL, map_sz, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (mapped == MAP_FAILED || (uintptr_t)mapped + map_sz > EMU_GUEST32_TOP) {
			free(hcopy);
			pthread_mutex_unlock(&g_intern_mutex);
			return -ENOMEM;
		}
		addr = (uint32_t)(uintptr_t)mapped;
		memcpy(mapped, s, need);
		if (map_sz - need > g_intern_rem) { g_intern_cur = (uint8_t*)mapped + need; g_intern_rem = map_sz - need; }
	}
	g_intern_list[g_intern_count++] = (struct intern_slot){ .hash = h, .len = (uint32_t)len, .guest_addr = addr, .host_str = hcopy };
	pthread_mutex_unlock(&g_intern_mutex);
	*out_addr = addr;
	return 0;
}

static int fail_overflow(const char* sym_name, const char* what, uint64_t raw)
{
	dprintf(2, "[mldr/emu32] dlsym32 %s: host %s return 0x%llx overflows i386 ABI\n",
		sym_name ? sym_name : "?", what, (unsigned long long)raw);
	return -EOVERFLOW;
}

int emu_dlsym32_marshal_call(
	const void* fn, const char* sym_name, const char* sig, struct emu_i386_state* st, emu_dlsym32_wrap_fn_t wrap_proc)
{
	return emu_dlsym32_marshal_call_ptrs(fn, sym_name, sig, st, wrap_proc, NULL);
}

int emu_dlsym32_marshal_call_ptrs(const void* fn, const char* sym_name, const char* sig, struct emu_i386_state* st,
	emu_dlsym32_wrap_fn_t wrap_proc, void* const* host_ptrs)
{
	if (!fn || !st || !emu_dlsym32_sig_valid(sig))
		return -EINVAL;
	st->ret_flags = 0;
	st->fpu_ret_bits = 0;

	struct emu_host_call call = {0};
	void* display_host = NULL;
	uint32_t display_guest = 0;
	const uint64_t arg_base = (uint64_t)st->esp + 4u;
	if (sig[0] == 'P') {
		uint32_t name_addr = 0;
		if (arg_base + 4u > EMU_GUEST32_TOP || emu_copy_from_guest(&name_addr, (const void*)(uintptr_t)arg_base, 4u) != 0)
			return -EFAULT;
		char proc_name[512];
		const int rc = name_addr ? emu_dlsym32_copy_cstr(name_addr, proc_name, sizeof(proc_name)) : -EINVAL;
		if (rc == -EFAULT)
			return -EFAULT;
		if (rc != 0) { st->eax = 0; return 0; }
		emu_host_call_add(&call, false, (uintptr_t)proc_name);
		const struct emu_aapcs64_ret ret = emu_host_call_run(&call, fn);
		const char* target_sig = ret.x0 ? emu_dlsym32_lookup_sig(proc_name) : NULL;
		// A GL function with a thunk, and a function that a library description covers: those of EGL, and the GL
		// functions that take the handles of EGL (glEGLImageTargetTexture2DOES)
		const struct emu_hl_library* egl_lib = NULL;
		if (ret.x0 && wrap_proc && (emu_dlsym32_gl_thunk_find(proc_name)
		    || (!target_sig && (strncmp(proc_name, "egl", 3) == 0 || strncmp(proc_name, "glEGL", 5) == 0)
		        && emu_hl_find_provider(proc_name, (void*)(uintptr_t)ret.x0, &egl_lib))))
			st->eax = emu_dlsym32_wrap((void*)(uintptr_t)ret.x0, proc_name, NULL, 0);
		else
			st->eax = (target_sig && wrap_proc) ? wrap_proc((void*)(uintptr_t)ret.x0, proc_name, target_sig) : 0;
		return 0;
	}

	size_t n_words = 0, w_idx = 0;
	for (const char* p = sig + 2; *p; p++)
		n_words += (*p == 'q' || *p == 'd') ? 2u : 1u;
	uint32_t words[2u * EMU_DLSYM32_MAX_ARGS];
	if (n_words > 0 && (arg_base + n_words * 4u > EMU_GUEST32_TOP ||
	    emu_copy_from_guest(words, (const void*)(uintptr_t)arg_base, n_words * 4u) != 0))
		return -EFAULT;

	for (const char* p = sig + 2; *p; p++) {
		const size_t arg = (size_t)(p - (sig + 2));
		if (*p == 'p' && host_ptrs != NULL && host_ptrs[arg] != NULL) {
			w_idx++;
			const uint64_t host = (uint64_t)(uintptr_t)host_ptrs[arg];
			emu_host_call_add(&call, false, host);
			continue;
		}
		if (*p == 'f' || *p == 'd') {
			const uint64_t lo = words[w_idx++];
			const uint64_t bits = (*p == 'd') ? (lo | ((uint64_t)words[w_idx++] << 32)) : lo;
			emu_host_call_add(&call, true, bits);
		} else {
			const uint32_t w = words[w_idx++];
			uint64_t val;
			if (*p == 'D') {
				if (!emu_arena32_shadow_get(w, EMU_SHADOW_X11_DISPLAY, &display_host, NULL)) {
					dprintf(2, "[mldr/emu32] dlsym32 %s: 0x%x is not a live guest Display\n", sym_name ? sym_name : "?", w);
					return -EFAULT;
				}
				display_guest = w;
				val = (uint64_t)(uintptr_t)display_host;
			} else {
				val = (*p == 'b') ? (w & 0xffU) :
					((*p == 'i' || *p == 'L') ? (uint64_t)(int64_t)(int32_t)w :
					((*p == 'q') ? ((uint64_t)w | ((uint64_t)words[w_idx++] << 32)) : (uint64_t)w));
			}
			emu_host_call_add(&call, false, val);
		}
	}

	const struct emu_aapcs64_ret ret = emu_host_call_run(&call, fn);
	if (display_host)
		(void)emu_x11_display_refresh(display_host, (void*)(uintptr_t)display_guest); // fails only on NULL, excluded above
	switch (sig[0]) {
	case 'v': st->eax = 0; return 0;
	case 'b': st->eax = (uint32_t)(ret.x0 & 0xffU); return 0;
	case 'i': case 'u': st->eax = (uint32_t)ret.x0; return 0;
	case 'L':
		if ((int64_t)ret.x0 < INT32_MIN || (int64_t)ret.x0 > INT32_MAX) return fail_overflow(sym_name, "long", ret.x0);
		st->eax = (uint32_t)(int32_t)(int64_t)ret.x0; return 0;
	case 'U':
		if (ret.x0 > UINT32_MAX) return fail_overflow(sym_name, "ulong", ret.x0);
		st->eax = (uint32_t)ret.x0; return 0;
	case 'p':
		if (ret.x0 >= EMU_GUEST32_TOP) return fail_overflow(sym_name, "pointer", ret.x0);
		st->eax = (uint32_t)ret.x0; return 0;
	case 'q':
		st->eax = (uint32_t)ret.x0; st->edx = (uint32_t)(ret.x0 >> 32); st->ret_flags |= EMU_I386_RET_EDX; return 0;
	case 'f': {
		const uint32_t fbits = (uint32_t)ret.d0_bits;
		float fv; memcpy(&fv, &fbits, sizeof(fv));
		const double dv = (double)fv; memcpy(&st->fpu_ret_bits, &dv, sizeof(dv));
		st->ret_flags |= EMU_I386_RET_X87_F64; st->eax = 0; return 0;
	}
	case 'd':
		st->fpu_ret_bits = ret.d0_bits; st->ret_flags |= EMU_I386_RET_X87_F64; st->eax = 0; return 0;
	case 'S': return emu_dlsym32_intern_string((const char*)(uintptr_t)ret.x0, &st->eax);
	default: return -EINVAL;
	}
}

long emu_dlsym32_dispatch(uint32_t slot, struct emu_i386_state* state)
{
	if (!state)
		return -EINVAL;
	if (slot >= __atomic_load_n(&g_dlsym32_count, __ATOMIC_ACQUIRE)) {
		dprintf(2, "[mldr/emu32] i386 dlsym dispatch on unallocated slot %u\n", slot);
		state->eax = (uint32_t)-ENOSYS;
		return -ENOSYS;
	}
	const struct dlsym32_slot entry = g_dlsym32_slots[slot];

	int rc;
	const uintptr_t outer_call = emu_guest_call_begin(state->esp);
	if (entry.thunk) {
		state->ret_flags = 0;
		state->fpu_ret_bits = 0;
		rc = entry.thunk(state, entry.target);
	} else if (entry.hl_lib) {
		rc = emu_hostlib32_call(entry.hl_lib, entry.hl_type, entry.hl_anns, entry.hl_nanns, entry.name, entry.target,
			state);
	} else {
		rc = emu_dlsym32_marshal_call(entry.target, entry.name, entry.sig, state, wrap_proc_cb);
	}
	emu_guest_call_end(outer_call);
	if (rc == -EOVERFLOW || rc == -ENOMEM) {
		if (rc == -ENOMEM)
			dprintf(2, "[mldr/emu32] dlsym32 %s: out of <4 GiB string memory\n", entry.name ? entry.name : "?");
		abort();
	}
	if (rc < 0) { state->eax = (uint32_t)rc; return rc; }
	return (long)(uint32_t)state->eax;
}
