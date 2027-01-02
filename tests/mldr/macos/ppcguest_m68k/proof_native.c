// Copyright (C) 2026 Darling contributors
//
// The program of proof.c on the host (arm64), against the provider shim in a window, through the guest wrapper and the model of the
// bridge (proof_bridge.c): proves the program itself before a PowerPC guest under ppcg_host can run it. The host is a window of guest
// memory, as tests/mldr/m68kb_cfm.c has it, with a map that gives 16 KiB pieces, the guest's mmap as LaunchCFMApp asks it.
#include <time.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wunused-function"
#include "m68kb_test.h"
#include "proof.h"
#include "cfm_m68k_internal.h"

// the seams of the wrapper (m68kb_guest_hooks.h): the real clock and zone, and where a guest address is
int64_t stub_test_time(void) { return (int64_t) time(NULL); }
uint32_t stub_test_zone(void)
{
	time_t now = time(NULL);
	struct tm tm;
	return localtime_r(&now, &tm) != NULL ? (uint32_t) (int32_t) tm.tm_gmtoff : 0;
}
const uint8_t* stub_test_guest(uint32_t address) { return G(address); }

void proof_say(const char* text) { (void) !write(1, text, strlen(text)); }

#define HOST_PAGE CFM_M68K_REGION_ALIGN // the host's largest page, from the one CMake variable
static uint32_t next_at = 0x10000000u;

static int host_map(void* ctx, uint32_t length, uint8_t** host, uint32_t* address)
{
	(void) ctx;
	if (map(next_at, length + HOST_PAGE) != G(next_at))
		return 0;
	*host = G(next_at);
	*address = next_at;
	next_at += (length + 2 * HOST_PAGE) & ~(HOST_PAGE - 1u);
	return 1;
}
static int host_protect(void* ctx, uint8_t* host, uint32_t length, unsigned prot)
{
	(void) ctx;
	return mprotect(host, length, (prot & CFM_PROT_READ ? PROT_READ : 0) | (prot & CFM_PROT_WRITE ? PROT_WRITE : 0)) == 0;
}
static void host_unmap(void* ctx, uint8_t* host, uint32_t length)
{
	(void) ctx;
	mprotect(host, length, PROT_READ | PROT_WRITE);
}
static const struct cfm_host host = { .map = host_map, .protect = host_protect, .unmap = host_unmap };

int main(void)
{
	setenv("TZ", "Asia/Kolkata", 1); // +5:30: not UTC and not a whole hour, so that a lost zone or a lost half hour shows
	tzset();
	if (!map_window())
		return 1;
	open_shim();
	const int bad = proof_run(&host, 19800, 1);
	check(pins_balanced(), "every unpin matches a pin, and nothing is left pinned");
	if (bad || atomic_load(&failures))
	{
		printf("FAIL: %d check(s) failed\n", bad + atomic_load(&failures));
		return 1;
	}
	printf("PASS proof_native\n");
	return 0;
}
