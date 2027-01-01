/* SPDX-License-Identifier: GPL-3.0-only */
/* The constant fields of the guest commpage for fixed CPUID and host values, byte by byte, and the host counts. */
#include <sys/mman.h>
#include <mach/mach_time.h>

/* the refresh's clocks: the host's, or the injected ones */
static uint64_t fake_abs, fake_asleep, fake_boot, fake_gap, fake_gaps;
static int faked;
static uint64_t t_absolute(void) { return faked ? fake_abs : mach_absolute_time(); }
static uint64_t t_continuous(void)
{
	if (!faked) return mach_continuous_time();
	const uint64_t now = fake_abs + fake_asleep;
	if (fake_gaps) { fake_gaps--; fake_abs += fake_gap; return now + fake_gap; } /* preempted between the reads */
	return now;
}
#define GUEST_COMMPAGE_ABSOLUTE() t_absolute()
#define GUEST_COMMPAGE_CONTINUOUS() t_continuous()
#define GUEST_COMMPAGE_BOOTTIME() (faked ? fake_boot : ha_clock_boottime_usec())
#include <sys/time.h>
static uint64_t fake_skew, fake_tod_gaps; /* the counter against absolute time; preemptions inside gettimeofday */
static uint64_t t_ticks(void);
static int t_tod(struct timeval *tv);
#define GUEST_COMMPAGE_TICKS() t_ticks()
#define GUEST_COMMPAGE_TOD(tv) t_tod(tv)
#include "guest_commpage.h"
#include "host/ha_clock.h"
#include "host/ha_page.h"
#include "host/ha_cpu.h"
#include <stdlib.h>
#include <sys/wait.h>

static uint64_t t_ticks(void) { return faked ? fake_abs + fake_skew : ha_clock_ticks(); }
static int t_tod(struct timeval *tv)
{
	if (faked && fake_tod_gaps) { fake_tod_gaps--; fake_abs += 2400000; } /* 100 ms */
	return guest_tod(tv);
}

#include <stdio.h>
#include <unistd.h>

static int g_fail;
#define CHECK(c) do { if (!(c)) { g_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static uint64_t get(const uint8_t *page, unsigned off, unsigned n)
{
	uint64_t v = 0;
	memcpy(&v, page + off, n);
	return v;
}

/* the guest's formula, as libsyscall's x86_64 _mach_absolute_time computes it from the page */
static uint64_t guest_read(const uint8_t *p, uint64_t tsc)
{
	const uint64_t d = (tsc - get(p, 0x50, 8)) << (get(p, 0x5c, 4) & 0x1f);
	return (uint64_t)((unsigned __int128)d * get(p, 0x58, 4) >> 32) + get(p, 0x60, 8);
}

static void clock_rows(void)
{
	static const struct { uint64_t freq; uint32_t tsc_scale; } hz[] = { { 24000000, 6 }, { 1000000000, 0 }, { 25000000, 0 } };
	_Alignas(16) static uint8_t p[4096];
	struct guest_commpage_clock c;
	const uint64_t start = 123456789012ull, day = 86400;

	for (size_t i = 0; i < sizeof hz / sizeof *hz; i++) {
		guest_commpage_clock_init(&c, hz[i].freq, hz[i].tsc_scale, start);
		guest_commpage_put_clock(p, &c);
		const uint64_t t = start + day * hz[i].freq;
		const uint64_t want = (uint64_t)((unsigned __int128)t * 1000000000u / hz[i].freq);
		const uint64_t got = guest_read(p, t << hz[i].tsc_scale);
		CHECK(got == guest_commpage_ns(&c, t));
		CHECK(got <= want && want - got < 100000); /* under 100 us a day */
		CHECK(get(p, 0x68, 4) != 0);
	}

	uint64_t last = 0, back = 0;
	for (int i = 0; i < 1000000; i++) {
		const uint64_t t = ha_clock_ticks();
		back += t < last;
		last = t;
	}
	CHECK(!back);
	const uint64_t slack = ha_clock_frequency() / 10000; /* 100 us */
	const uint64_t a = mach_absolute_time(), t = ha_clock_ticks(), b = mach_absolute_time();
	CHECK(t + slack >= a && t <= b + slack);

	guest_commpage_clock_init(&c, 24000000, 6, 0);
	memset(p, 0, sizeof p);
	guest_commpage_set_times(p, &c, 0, 5);
	CHECK(get(p, 0xc0, 8) == 0 && get(p, 0xc8, 8) == 5);
	guest_commpage_set_times(p, &c, 24000, 5); /* 1 ms */
	CHECK(get(p, 0xc0, 8) == 1000000);
	guest_commpage_set_times(p, &c, 24000 + 23999, 5);
	CHECK(get(p, 0xc0, 8) == 1000000);
	guest_commpage_set_times(p, &c, 0, 5); /* never back */
	CHECK(get(p, 0xc0, 8) == 1000000);

	faked = 1;
	fake_abs = 1000000, fake_asleep = 48000, fake_boot = 7;
	guest_commpage_refresh(p, &c); /* a jump of continuous time is sleep */
	CHECK(get(p, 0xc0, 8) == 2000000 && get(p, 0xc8, 8) == 7);
	fake_boot = 6; /* the host's clock was set, without sleep */
	guest_commpage_refresh(p, &c);
	CHECK(get(p, 0xc0, 8) == 2000000 && get(p, 0xc8, 8) == 6);
	fake_gap = 2400000, fake_gaps = 1; /* 100 ms between the reads, once */
	guest_commpage_refresh(p, &c);
	CHECK(get(p, 0xc0, 8) == 2000000);
	fake_gaps = 1000; /* at every try */
	fake_boot = 9;
	guest_commpage_refresh(p, &c);
	CHECK(get(p, 0xc0, 8) == 2000000 && get(p, 0xc8, 8) == 6 && fake_gaps == 1000 - 8);
	fake_gaps = 0;
	faked = 0;

	struct timeval boot = { 0, 0 };
	size_t blen = sizeof boot;
	int name[2] = { CTL_KERN, KERN_BOOTTIME };
	CHECK(sysctl(name, 2, &boot, &blen, NULL, 0) == 0);
	CHECK(ha_clock_boottime_usec() == (uint64_t)boot.tv_sec * 1000000 + (uint64_t)boot.tv_usec);
	guest_commpage_clock_init(&c, ha_clock_frequency(), 6, 0); /* the real clock has the host's frequency */
	memset(p, 0, sizeof p);
	guest_commpage_refresh(p, &c);
	uint64_t a0, cont, a1;
	do { a0 = mach_absolute_time(); cont = mach_continuous_time(); a1 = mach_absolute_time(); } while (a1 - a0 > ha_clock_frequency() / 50000);
	const uint64_t asleep = (cont - a0) * 1000 / (ha_clock_frequency() / 1000000);
	CHECK(get(p, 0xc0, 8) + 2000000 > asleep && get(p, 0xc0, 8) < asleep + 2000000);

	const size_t len = HA_PAGE_SIZE;
	uint8_t *ro = mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	CHECK(ro != MAP_FAILED);
	ro[0x4d] = 12;
	uint8_t *rw = guest_commpage_alias(ro, len);
	CHECK(rw && rw != ro && mprotect(ro, len, PROT_READ) == 0);
	mach_vm_address_t at = (mach_vm_address_t)rw;
	mach_vm_size_t size = 0;
	vm_region_basic_info_data_64_t info = { 0 };
	mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
	mach_port_t object;
	const int writable = rw && mach_vm_region(mach_task_self(), &at, &size, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&info,
						  &count, &object) == KERN_SUCCESS && info.protection & VM_PROT_WRITE;
	CHECK(writable); /* a store through it would otherwise end the test with a fault */
	if (writable) {
		CHECK(rw[0x4d] == 12);
		rw[0xc0] = 7;
		CHECK(ro[0xc0] == 7);
	}
}


/* the start: no sample may be skipped over, and both commpage words are checked */
static void start_rows(uint8_t *p)
{
	struct guest_commpage_clock c;
	struct timeval boot = { 0, 0 };
	size_t n = sizeof boot;
	int name[2] = { CTL_KERN, KERN_BOOTTIME };
	CHECK(sysctl(name, 2, &boot, &n, NULL, 0) == 0);
	const uint64_t real_boot = (uint64_t)boot.tv_sec * 1000000 + (uint64_t)boot.tv_usec;

	guest_commpage_clock_init(&c, 24000000, 6, 0);
	memset(p, 0, 4096);
	faked = 1;
	fake_abs = 1000000, fake_asleep = 48000, fake_boot = 7, fake_gap = 2400000, fake_gaps = 8;
	CHECK(guest_commpage_first_times(p, &c) && get(p, 0xc0, 8) == 2000000 && get(p, 0xc8, 8) == 7);
	memset(p, 0, 4096);
	fake_gaps = 1000000;
	CHECK(!guest_commpage_first_times(p, &c) && get(p, 0xc8, 8) == 0);
	fake_gaps = 0;

	fake_boot = real_boot, fake_skew = 2400; /* 100 us: the limit */
	CHECK(guest_commpage_check_host(24000000) == NULL);
	fake_skew = 2401;
	CHECK(guest_commpage_check_host(24000000) != NULL);
	fake_skew = (uint64_t)-2401;
	CHECK(guest_commpage_check_host(24000000) != NULL);
	fake_skew = 0, fake_boot = real_boot + 1;
	CHECK(guest_commpage_check_host(24000000) != NULL);

	/* the pair is of one moment: a preempted try does not count */
	struct timeval tv = { 0, 0 };
	uint64_t ns = 0;
	fake_tod_gaps = 3;
	const uint64_t from = fake_abs;
	CHECK(guest_commpage_gettimeofday(&c, &tv, &ns) == 0 && tv.tv_sec > 0);
	CHECK(ns == guest_commpage_ns(&c, from + 3 * 2400000));
	fake_tod_gaps = 100000;
	CHECK(guest_commpage_gettimeofday(&c, &tv, &ns) == 0 && fake_tod_gaps == 100000 - 1000);
	fake_tod_gaps = 0;
	faked = 0;
	CHECK(guest_commpage_check_host(ha_clock_frequency()) == NULL);
}

/* TSD slot 8 of a fresh thread, before and after what a guest thread runs for gettimeofday. Each case runs in a new
 * process of this program, because only the first call of a process may write the slot. */
static uint64_t slot8(void) { return ((const uint64_t *)ha_cpu_thread_id())[8]; }

static void *slot8_thread(void *mode)
{
	struct timeval tv;
	struct timezone tz = { 0, 0 };
	struct guest_commpage_clock c;
	uint64_t ns = 0;
	guest_commpage_clock_init(&c, ha_clock_frequency(), 6, ha_clock_ticks());
	if (slot8()) return (void *)2;
	if (!strcmp(mode, "time")) {
		if (guest_tod(&tv) || guest_commpage_gettimeofday(&c, &tv, &ns)) return (void *)3;
	} else if (!strcmp(mode, "zone")) {
		if (guest_zone_read(&tz) || guest_tod(&tv)) return (void *)3;
	} else if (gettimeofday(&tv, &tz)) { /* control: the call a guest thread must not make */
		return (void *)3;
	}
	return (void *)(uintptr_t)(slot8() != 0);
}

static int slot8_child(char *mode)
{
	if (!strcmp(mode, "value")) { /* the TZ rule set by zone_row is the source: 3 h 30 min east of Greenwich, no summer time */
		struct timezone z = { 7, 7 };
		if (guest_zone_read(&z)) return 4;
		if (z.tz_minuteswest == -210 && z.tz_dsttime == 0) return 0;
		printf("zone read: %d %d, TZ says -210 0\n", z.tz_minuteswest, z.tz_dsttime);
		return 1;
	}
	pthread_t t;
	void *r = (void *)4;
	return pthread_create(&t, NULL, slot8_thread, mode) || pthread_join(t, &r) ? 4 : (int)(uintptr_t)r;
}

/* The zone's value, under a zone of the test's own, so that a host in UTC proves as much as any other. */
static void zone_row(const char *self)
{
	int status = -1;
	fflush(stdout);
	const pid_t pid = fork();
	if (pid == 0) {
		setenv("TZ", "XYZ-3:30", 1);
		execl(self, self, "value", (char *)NULL);
		_exit(5);
	}
	CHECK(pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
}

static void slot8_rows(const char *self)
{
	if (strcmp(HA_CPU_NAME, "arm64")) return; /* guests run on arm64 hosts only */
	static const struct { const char *mode; int want; } row[] = { { "time", 0 }, { "zone", 0 }, { "control", 1 } };
	for (size_t i = 0; i < sizeof row / sizeof *row; i++) {
		int status = -1;
		const pid_t pid = fork();
		if (pid == 0) {
			execl(self, self, row[i].mode, (char *)NULL);
			_exit(5);
		}
		CHECK(pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status));
		const int got = WEXITSTATUS(status);
		if (got != row[i].want) {
			g_fail++;
			printf("FAIL slot 8 case %s: %d (want %d; 1: written)\n", row[i].mode, got, row[i].want);
		}
		printf("slot 8 of a fresh thread, case %s: %s\n", row[i].mode, got == 0 ? "stays 0" : got == 1 ? "written" : "error");
	}
}

int main(int argc, char **argv)
{
	if (argc == 2) return slot8_child(argv[1]);
	/* one CPUID feature each, so that a swapped register or bit shows */
	const struct { struct guest_commpage_cpu cpu; uint64_t cap; } feat[] = {
		{ { 0, 0, 1u << 23, 0, 0 }, 0x1 },  { { 0, 0, 1u << 25, 0, 0 }, 0x2 },  { { 0, 0, 1u << 26, 0, 0 }, 0x4 },
		{ { 0, 1u << 0, 0, 0, 0 }, 0x8 },   { { 0, 1u << 9, 0, 0, 0 }, 0x100 }, { { 0, 1u << 19, 0, 0, 0 }, 0x400 },
		{ { 0, 1u << 20, 0, 0, 0 }, 0x800 }, { { 0, 1u << 25, 0, 0, 0 }, 0x1000 }, { { 0, 1u << 28, 0, 0, 0 }, 0x1000000 },
		{ { 0, 1u << 30, 0, 0, 0 }, 0x2000000 }, { { 0, 1u << 29, 0, 0, 0 }, 0x4000000 }, { { 0, 1u << 12, 0, 0, 0 }, 0x10000000 },
		{ { 0, 0, 0, 1u << 9, 0 }, 0x8000000 }, { { 0, 0, 0, 1u << 5, 0 }, 0x20000000 }, { { 0, 0, 0, 1u << 3, 0 }, 0x40000000 },
		{ { 0, 0, 0, 1u << 8, 0 }, 0x80000000u }, { { 0, 0, 0, 0, 1u << 29 }, 0x200 }, { { 0, 0, 0, 1u << 18, 0 }, 0x800000000ull },
		{ { 0, 0, 0, 1u << 19, 0 }, 0x400000000ull },
	};
	const struct guest_commpage_host host = { 12, 11, 10, 0x123456789ull };
	static uint8_t page[4096], zero[4096];
	struct guest_commpage_cpu none = { 8u << 8, 0, 0, 0, 0 };
	const uint64_t base = 0x4000000000000000ull | 12u << 16 | 0x80 | 0x20; /* translated, 12 CPUs, fast TLS, 64 byte lines */

	guest_commpage_fill(page, false, &none, &host);
	CHECK(!memcmp(page, "commpage 64-bit", 16));
	CHECK(get(page, 0x10, 8) == base);
	CHECK(get(page, 0x1e, 2) == 14);
	CHECK(get(page, 0x20, 4) == (uint32_t)base && get(page, 0x22, 1) == 12);
	CHECK(get(page, 0x26, 2) == 64);
	CHECK(get(page, 0x34, 1) == 11 && get(page, 0x35, 1) == 10 && get(page, 0x36, 1) == 12);
	CHECK(get(page, 0x38, 8) == 0x123456789ull);
	CHECK(get(page, 0x4d, 1) == 12 && get(page, 0x4e, 1) == 12);
	/* nothing else: time fields, cpufamily and approximate time are zero */
	memset(page + 0x10, 0, 0x18 - 0x10);
	memset(page + 0x1e, 0, 0x28 - 0x1e);
	memset(page + 0x34, 0, 0x40 - 0x34);
	memset(page + 0x4d, 0, 2);
	CHECK(!memcmp(page + 16, zero + 16, sizeof page - 16));

	for (size_t i = 0; i < sizeof feat / sizeof *feat; i++) {
		struct guest_commpage_cpu cpu = feat[i].cpu;
		cpu.leaf1_ebx = 8u << 8;
		guest_commpage_fill(page, true, &cpu, &host);
		if (get(page, 0x10, 8) != (base | feat[i].cap)) {
			g_fail++;
			printf("FAIL feature %zu: caps 0x%llx, want 0x%llx\n", i, (unsigned long long)get(page, 0x10, 8),
			       (unsigned long long)(base | feat[i].cap));
		}
	}
	CHECK(!memcmp(page, "commpage 32-bit", 16));

	const struct guest_commpage_host one = { 1, 1, 1, 1 }, many = { 300, 1, 1, 1 };
	guest_commpage_fill(page, false, &none, &one);
	CHECK(get(page, 0x10, 8) & 0x8000); /* kUP */
	guest_commpage_fill(page, false, &none, &many);
	CHECK(get(page, 0x22, 1) == 0xff && get(page, 0x36, 1) == 0xff && !(get(page, 0x10, 8) & 0x8000));

	struct guest_commpage_host h = { 0, 0, 0, 0 };
	CHECK(guest_commpage_read_host(&h) == 0);
	CHECK(h.ncpus == (uint32_t)sysconf(_SC_NPROCESSORS_CONF) && h.active >= 1 && h.active <= h.ncpus);
	CHECK(h.physical >= 1 && h.physical <= h.ncpus);
	CHECK(h.memsize == (uint64_t)sysconf(_SC_PHYS_PAGES) * (uint64_t)sysconf(_SC_PAGESIZE));

	clock_rows();
	static _Alignas(16) uint8_t start[4096];
	start_rows(start);
	zone_row(argv[0]);
	slot8_rows(argv[0]);

	if (g_fail) { printf("guest_commpage_test: %d failures\n", g_fail); return 1; }
	printf("guest_commpage_test: ok\n");
	return 0;
}
