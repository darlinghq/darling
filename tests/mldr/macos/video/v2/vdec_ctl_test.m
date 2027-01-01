/* SPDX-License-Identifier: GPL-3.0-only */
/* The vdec control path (vdec_ctl.m) against a fake provider core and fake rings, with real Mach ports, memory entries and
 * VideoToolbox. Usage: vdec_ctl_test <clip.mov>. Built with -DDH_TEST_HOOKS. Every case ends with the names, mappings, rings
 * and threads it made gone. */

#include "clip_samples.h"
#include "vdec_ctl_fake.h"
#include "vdec_bell_stand_in.h"
#include "vdec_rings_fake.h"
#include "vdec_ctl_harness.h"
#include "vdec_ctl_cases.h"
#include "vdec_ctl_start.h"

int main(int argc, char **argv)
{
	@autoreleasepool {
		if (argc != 2) {
			fprintf(stderr, "usage: vdec_ctl_test <clip>\n");
			return 2;
		}
		vdec_test_bell_ok = bell_ok_in_process;
		g_ctlq = dispatch_queue_create("dh.control", DISPATCH_QUEUE_SERIAL);
		AVURLAsset *a = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@(argv[1])] options:nil];
		NSArray<ClipSample *> *smp = clip_samples(a);
		g_avcc = clip_avcc(a);
		t_decode(a, smp, DH_VPIX_420V, 0);
		t_decode(a, smp, DH_VPIX_420F, DH_VDEC_LOW_LATENCY);
		t_decode(a, smp, DH_VPIX_BGRA, 0);
		t_refuse(a);
		t_limits(a);
		t_same_port(a);
		t_kobject_bell(a);
		t_mode_change(a);
		t_caps(a);
		t_leaks(a);
		t_undelivered(a);
		t_start(a);
		t_start_ports(a);
		t_engine_fail(a);
		t_answer_once(a);
		t_start_dead_reply(a);
		t_close_stuck(a, smp);
		t_close_counts_drain(a, smp);
		t_pool_close(a);
		t_guest_dies(a, smp);
		t_close_many(a, smp);
		t_churn(a, smp, 0);
		t_churn(a, smp, 1);
#if __has_feature(thread_sanitizer)
		t_start_close_race(a);
#endif
		CHECK(!g_reserved && !atomic_load(&g_rings_live), @"left behind");
		puts("vdec_ctl_test OK");
	}
	return 0;
}
