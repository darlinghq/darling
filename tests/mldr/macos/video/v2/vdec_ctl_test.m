/* SPDX-License-Identifier: GPL-3.0-only */
/* The vdec control path (vdec_ctl.m) against a fake provider core and fake rings, with real Mach ports, memory entries and
 * VideoToolbox. Usage: vdec_ctl_test <clip.mov>. Built with -DDH_TEST_HOOKS. Every case ends with the names, mappings, rings
 * and threads it made gone. */

#include "clip_samples.h"
#include "vdec_ctl_fake.h"
#include "vdec_rings_fake.h"
#include "vdec_ctl_harness.h"
#include "vdec_ctl_start.h"

int main(int argc, char **argv)
{
	@autoreleasepool {
		if (argc != 2) {
			fprintf(stderr, "usage: vdec_ctl_test <clip>\n");
			return 2;
		}
		g_ctlq = dispatch_queue_create("dh.control", DISPATCH_QUEUE_SERIAL);
		AVURLAsset *a = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@(argv[1])] options:nil];
		NSArray<ClipSample *> *smp = clip_samples(a);
		g_avcc = clip_avcc(a);
		t_start(a);
		t_engine_fail(a);
		t_answer_once(a);
		t_close_stuck(a, smp);
		t_pool_close(a);
		t_guest_dies(a, smp);
		CHECK(!g_reserved && !atomic_load(&g_rings_live), @"left behind");
		puts("vdec_ctl_test OK");
	}
	return 0;
}
