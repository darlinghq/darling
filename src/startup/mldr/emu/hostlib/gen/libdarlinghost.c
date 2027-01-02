// Written by hand in hostlib-gen.py's format from libdarlinghost.hostlib and darlinghost.h (the generator does not run on macOS):
// hostlib_gen_check.py rebuilds it and fails on any difference, so change it with that script's --write.
// The functions libdarlinghost.dylib exports, with their types in the i386, x86_64 and ppc32 ABIs.

#include "../../emu_hostlib.h"

static const char strings[] =
	"\0" "int (unsigned int, unsigned int, dh_audio_clock_t *)\0" "int\0" "unsigned int\0" "dh_audio_clock_t *\0"
	"dh_audio_clock_t\0" "int (unsigned int, unsigned int)\0" "int (unsigned int, dh_audio_device_info *)\0"
	"dh_audio_device_info *\0" "dh_audio_device_info\0" "int (unsigned int, dh_audio_desc *, unsigned int *)\0"
	"dh_audio_desc *\0" "dh_audio_desc\0" "unsigned int *\0"
	"int (unsigned int, unsigned int, void *, unsigned int, unsigned int *)\0" "void *\0" "void\0"
	"int (unsigned int, unsigned int, const void *, unsigned int, unsigned int, unsigned int *)\0" "const void *\0"
	"const void\0" "int (unsigned int, unsigned int, unsigned int *, unsigned int *, unsigned int *)\0"
	"int (unsigned int)\0" "int (unsigned int, unsigned int, unsigned int *)\0"
	"int (unsigned int, unsigned int, const dh_event *)\0" "const dh_event *\0" "dh_event\0" "const dh_event\0"
	"int (unsigned int, unsigned int, unsigned int, unsigned int, unsigned int *, unsigned int *, unsigned int *)\0"
	"int (unsigned int, unsigned int, dh_event *, unsigned int)\0" "dh_event *\0"
	"int (unsigned int, unsigned int, const dh_present_desc *, const void *, unsigned int, const dh_rect *, unsigned int)\0"
	"const dh_present_desc *\0" "dh_present_desc\0" "const dh_present_desc\0" "const dh_rect *\0" "dh_rect\0"
	"const dh_rect\0"
	"int (unsigned int, unsigned int, void *, unsigned int, unsigned int, unsigned int *, unsigned int *, unsigned int *)\0"
	"int (unsigned int, unsigned int, dh_screen_info_t *)\0" "dh_screen_info_t *\0" "dh_screen_info_t\0"
	"int (unsigned int, unsigned int, unsigned int, unsigned int, unsigned int, unsigned int)\0"
	"int (unsigned int, const dh_test_target *, const dh_event *)\0" "const dh_test_target *\0" "dh_test_target\0"
	"const dh_test_target\0"
	"int (unsigned int, const dh_test_target *, void *, unsigned int, unsigned int, unsigned int *, unsigned int *, unsigned int *)\0"
	"int (unsigned int, unsigned int, unsigned int)\0"
	"int (unsigned int, unsigned int, unsigned int, void *, unsigned int, const dh_plane_layout *)\0"
	"const dh_plane_layout *\0" "dh_plane_layout\0" "unsigned int[3]\0" "const dh_plane_layout\0"
	"int (unsigned int, const dh_vdec_desc *, const void *, unsigned int, unsigned int *)\0" "const dh_vdec_desc *\0"
	"dh_vdec_desc\0" "const dh_vdec_desc\0" "int (unsigned int, unsigned int, unsigned int, unsigned int, unsigned int)\0"
	"int (unsigned int, unsigned int, dh_vdec_frame *, unsigned int)\0" "dh_vdec_frame *\0" "dh_vdec_frame\0"
	"int (unsigned int, unsigned int, const dh_vdec_record *, const void *, unsigned int, unsigned int)\0"
	"const dh_vdec_record *\0" "dh_vdec_record\0" "const dh_vdec_record\0"
	"int (unsigned int, const dh_window_desc *, unsigned int *)\0" "const dh_window_desc *\0" "dh_window_desc\0"
	"const dh_window_desc\0"
	"int (unsigned int, unsigned int, unsigned int, const dh_window_desc *, const void *, unsigned int)\0" "ticks_lo\0"
	"ticks_hi\0" "frames_lo\0" "frames_hi\0" "consumed_lo\0" "consumed_hi\0" "rate_hz\0" "period_frames\0"
	"latency_frames\0" "timebase_numer\0" "timebase_denom\0" "underruns\0" "flags\0" "generation\0" "channels\0"
	"format\0" "latency_us\0" "ring_frames\0" "type\0" "x\0" "y\0" "code\0" "mods\0" "time_lo\0" "time_hi\0" "w\0" "h\0"
	"stride_px\0" "scale_pct\0" "refresh_mhz\0" "vis_x\0" "vis_y\0" "vis_w\0" "vis_h\0" "pidversion_lo\0"
	"pidversion_hi\0" "win\0" "n_planes\0" "dst_offset\0" "bytes_per_row\0" "codec\0" "out_format\0" "ring_bytes\0"
	"slots\0" "kind\0" "slot\0" "status\0" "host_status\0" "pts_lo\0" "pts_hi\0" "dur_lo\0" "dur_hi\0" "timescale\0"
	"token_lo\0" "token_hi\0" "pixel_format\0" "cicp_primaries\0" "cicp_transfer\0" "cicp_matrix\0" "full_range\0"
	"plane_offset\0" "plane_bytes_per_row\0" "plane_height\0" "len\0" "dts_lo\0" "dts_hi\0" "max_w\0" "max_h\0" "style\0"
	"pixel_order\0" "alpha\0" "dh_audio_clock\0" "dh_audio_close\0" "dh_audio_get_device\0" "dh_audio_open\0"
	"dh_audio_read_offscreen\0" "dh_audio_write\0" "dh_connect\0" "dh_disconnect\0" "dh_doorbell_port\0"
	"dh_inject_event\0" "dh_map\0" "dh_next_event\0" "dh_present\0" "dh_readback\0" "dh_screen_info\0" "dh_sync\0"
	"dh_test_inject\0" "dh_test_readback\0" "dh_unmap\0" "dh_vdec_copy_frame\0" "dh_vdec_create\0" "dh_vdec_destroy\0"
	"dh_vdec_flush\0" "dh_vdec_next\0" "dh_vdec_release\0" "dh_vdec_submit\0" "dh_window_create\0" "dh_window_destroy\0"
	"dh_window_set\0"
	;

static const struct emu_hl_type types[] = {
	/* 0 */ { EMU_HL_FUNCTION, 0, 1, 0, 3, { 0, 0, 0 }, { 0, 0, 0 }, 1 /* int (unsigned int, unsigned int, dh_audio_clock_t *) */ },
	/* 1 */ { EMU_HL_SINT, EMU_HL_F_SAME, 0, 0, 0, { 4, 4, 4 }, { 4, 4, 4 }, 54 /* int */ },
	/* 2 */ { EMU_HL_UINT, EMU_HL_F_SAME, 0, 0, 0, { 4, 4, 4 }, { 4, 4, 4 }, 58 /* unsigned int */ },
	/* 3 */ { EMU_HL_POINTER, 0, 4, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 71 /* dh_audio_clock_t * */ },
	/* 4 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 0, 12, { 48, 48, 48 }, { 4, 4, 4 }, 90 /* dh_audio_clock_t */ },
	/* 5 */ { EMU_HL_FUNCTION, 0, 1, 3, 2, { 0, 0, 0 }, { 0, 0, 0 }, 107 /* int (unsigned int, unsigned int) */ },
	/* 6 */ { EMU_HL_FUNCTION, 0, 1, 5, 2, { 0, 0, 0 }, { 0, 0, 0 }, 140 /* int (unsigned int, dh_audio_device_info *) */ },
	/* 7 */ { EMU_HL_POINTER, 0, 8, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 183 /* dh_audio_device_info * */ },
	/* 8 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 12, 5, { 20, 20, 20 }, { 4, 4, 4 }, 206 /* dh_audio_device_info */ },
	/* 9 */ { EMU_HL_FUNCTION, 0, 1, 7, 3, { 0, 0, 0 }, { 0, 0, 0 }, 227 /* int (unsigned int, dh_audio_desc *, unsigned int *) */ },
	/* 10 */ { EMU_HL_POINTER, 0, 11, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 279 /* dh_audio_desc * */ },
	/* 11 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 17, 7, { 28, 28, 28 }, { 4, 4, 4 }, 295 /* dh_audio_desc */ },
	/* 12 */ { EMU_HL_POINTER, 0, 2, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 309 /* unsigned int * */ },
	/* 13 */ { EMU_HL_FUNCTION, 0, 1, 10, 5, { 0, 0, 0 }, { 0, 0, 0 }, 324 /* int (unsigned int, unsigned int, void *, unsigned int, unsigned int *) */ },
	/* 14 */ { EMU_HL_POINTER, 0, 15, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 395 /* void * */ },
	/* 15 */ { EMU_HL_VOID, 0, 0, 0, 0, { 0, 0, 0 }, { 0, 0, 0 }, 402 /* void */ },
	/* 16 */ { EMU_HL_FUNCTION, 0, 1, 15, 6, { 0, 0, 0 }, { 0, 0, 0 }, 407 /* int (unsigned int, unsigned int, const void *, unsigned int, unsigned int, unsigned int *) */ },
	/* 17 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 18, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 498 /* const void * */ },
	/* 18 */ { EMU_HL_VOID, 0, 0, 0, 0, { 0, 0, 0 }, { 0, 0, 0 }, 511 /* const void */ },
	/* 19 */ { EMU_HL_FUNCTION, 0, 1, 21, 5, { 0, 0, 0 }, { 0, 0, 0 }, 522 /* int (unsigned int, unsigned int, unsigned int *, unsigned int *, unsigned int *) */ },
	/* 20 */ { EMU_HL_FUNCTION, 0, 1, 26, 1, { 0, 0, 0 }, { 0, 0, 0 }, 603 /* int (unsigned int) */ },
	/* 21 */ { EMU_HL_FUNCTION, 0, 1, 27, 3, { 0, 0, 0 }, { 0, 0, 0 }, 622 /* int (unsigned int, unsigned int, unsigned int *) */ },
	/* 22 */ { EMU_HL_FUNCTION, 0, 1, 30, 3, { 0, 0, 0 }, { 0, 0, 0 }, 671 /* int (unsigned int, unsigned int, const dh_event *) */ },
	/* 23 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 25, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 722 /* const dh_event * */ },
	/* 24 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 24, 8, { 32, 32, 32 }, { 4, 4, 4 }, 739 /* dh_event */ },
	/* 25 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 24, 8, { 32, 32, 32 }, { 4, 4, 4 }, 748 /* const dh_event */ },
	/* 26 */ { EMU_HL_FUNCTION, 0, 1, 33, 7, { 0, 0, 0 }, { 0, 0, 0 }, 763 /* int (unsigned int, unsigned int, unsigned int, unsigned int, unsigned int *, unsigned int *, unsigned int *) */ },
	/* 27 */ { EMU_HL_FUNCTION, 0, 1, 40, 4, { 0, 0, 0 }, { 0, 0, 0 }, 872 /* int (unsigned int, unsigned int, dh_event *, unsigned int) */ },
	/* 28 */ { EMU_HL_POINTER, 0, 24, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 931 /* dh_event * */ },
	/* 29 */ { EMU_HL_FUNCTION, 0, 1, 44, 7, { 0, 0, 0 }, { 0, 0, 0 }, 942 /* int (unsigned int, unsigned int, const dh_present_desc *, const void *, unsigned int, const dh_rect *, unsigned int) */ },
	/* 30 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 32, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 1059 /* const dh_present_desc * */ },
	/* 31 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 32, 5, { 20, 20, 20 }, { 4, 4, 4 }, 1083 /* dh_present_desc */ },
	/* 32 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 32, 5, { 20, 20, 20 }, { 4, 4, 4 }, 1099 /* const dh_present_desc */ },
	/* 33 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 35, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 1121 /* const dh_rect * */ },
	/* 34 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 37, 4, { 16, 16, 16 }, { 4, 4, 4 }, 1137 /* dh_rect */ },
	/* 35 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 37, 4, { 16, 16, 16 }, { 4, 4, 4 }, 1145 /* const dh_rect */ },
	/* 36 */ { EMU_HL_FUNCTION, 0, 1, 51, 8, { 0, 0, 0 }, { 0, 0, 0 }, 1159 /* int (unsigned int, unsigned int, void *, unsigned int, unsigned int, unsigned int *, unsigned int *, unsigned int *) */ },
	/* 37 */ { EMU_HL_FUNCTION, 0, 1, 59, 3, { 0, 0, 0 }, { 0, 0, 0 }, 1276 /* int (unsigned int, unsigned int, dh_screen_info_t *) */ },
	/* 38 */ { EMU_HL_POINTER, 0, 39, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 1329 /* dh_screen_info_t * */ },
	/* 39 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 41, 10, { 40, 40, 40 }, { 4, 4, 4 }, 1348 /* dh_screen_info_t */ },
	/* 40 */ { EMU_HL_FUNCTION, 0, 1, 62, 6, { 0, 0, 0 }, { 0, 0, 0 }, 1365 /* int (unsigned int, unsigned int, unsigned int, unsigned int, unsigned int, unsigned int) */ },
	/* 41 */ { EMU_HL_FUNCTION, 0, 1, 68, 3, { 0, 0, 0 }, { 0, 0, 0 }, 1454 /* int (unsigned int, const dh_test_target *, const dh_event *) */ },
	/* 42 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 44, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 1515 /* const dh_test_target * */ },
	/* 43 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 51, 3, { 12, 12, 12 }, { 4, 4, 4 }, 1538 /* dh_test_target */ },
	/* 44 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 51, 3, { 12, 12, 12 }, { 4, 4, 4 }, 1553 /* const dh_test_target */ },
	/* 45 */ { EMU_HL_FUNCTION, 0, 1, 71, 8, { 0, 0, 0 }, { 0, 0, 0 }, 1574 /* int (unsigned int, const dh_test_target *, void *, unsigned int, unsigned int, unsigned int *, unsigned int *, unsigned int *) */ },
	/* 46 */ { EMU_HL_FUNCTION, 0, 1, 79, 3, { 0, 0, 0 }, { 0, 0, 0 }, 1701 /* int (unsigned int, unsigned int, unsigned int) */ },
	/* 47 */ { EMU_HL_FUNCTION, 0, 1, 82, 6, { 0, 0, 0 }, { 0, 0, 0 }, 1748 /* int (unsigned int, unsigned int, unsigned int, void *, unsigned int, const dh_plane_layout *) */ },
	/* 48 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 51, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 1842 /* const dh_plane_layout * */ },
	/* 49 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 54, 3, { 28, 28, 28 }, { 4, 4, 4 }, 1866 /* dh_plane_layout */ },
	/* 50 */ { EMU_HL_ARRAY, EMU_HL_F_SAME, 2, 0, 3, { 12, 12, 12 }, { 4, 4, 4 }, 1882 /* unsigned int[3] */ },
	/* 51 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 54, 3, { 28, 28, 28 }, { 4, 4, 4 }, 1898 /* const dh_plane_layout */ },
	/* 52 */ { EMU_HL_FUNCTION, 0, 1, 88, 5, { 0, 0, 0 }, { 0, 0, 0 }, 1920 /* int (unsigned int, const dh_vdec_desc *, const void *, unsigned int, unsigned int *) */ },
	/* 53 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 55, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 2005 /* const dh_vdec_desc * */ },
	/* 54 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 57, 7, { 28, 28, 28 }, { 4, 4, 4 }, 2026 /* dh_vdec_desc */ },
	/* 55 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 57, 7, { 28, 28, 28 }, { 4, 4, 4 }, 2039 /* const dh_vdec_desc */ },
	/* 56 */ { EMU_HL_FUNCTION, 0, 1, 93, 5, { 0, 0, 0 }, { 0, 0, 0 }, 2058 /* int (unsigned int, unsigned int, unsigned int, unsigned int, unsigned int) */ },
	/* 57 */ { EMU_HL_FUNCTION, 0, 1, 98, 4, { 0, 0, 0 }, { 0, 0, 0 }, 2133 /* int (unsigned int, unsigned int, dh_vdec_frame *, unsigned int) */ },
	/* 58 */ { EMU_HL_POINTER, 0, 59, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 2197 /* dh_vdec_frame * */ },
	/* 59 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 64, 23, { 116, 116, 116 }, { 4, 4, 4 }, 2213 /* dh_vdec_frame */ },
	/* 60 */ { EMU_HL_FUNCTION, 0, 1, 102, 6, { 0, 0, 0 }, { 0, 0, 0 }, 2227 /* int (unsigned int, unsigned int, const dh_vdec_record *, const void *, unsigned int, unsigned int) */ },
	/* 61 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 63, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 2326 /* const dh_vdec_record * */ },
	/* 62 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 87, 11, { 44, 44, 44 }, { 4, 4, 4 }, 2349 /* dh_vdec_record */ },
	/* 63 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 87, 11, { 44, 44, 44 }, { 4, 4, 4 }, 2364 /* const dh_vdec_record */ },
	/* 64 */ { EMU_HL_FUNCTION, 0, 1, 108, 3, { 0, 0, 0 }, { 0, 0, 0 }, 2385 /* int (unsigned int, const dh_window_desc *, unsigned int *) */ },
	/* 65 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 67, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 2444 /* const dh_window_desc * */ },
	/* 66 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 98, 10, { 40, 40, 40 }, { 4, 4, 4 }, 2467 /* dh_window_desc */ },
	/* 67 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 98, 10, { 40, 40, 40 }, { 4, 4, 4 }, 2482 /* const dh_window_desc */ },
	/* 68 */ { EMU_HL_FUNCTION, 0, 1, 111, 6, { 0, 0, 0 }, { 0, 0, 0 }, 2503 /* int (unsigned int, unsigned int, unsigned int, const dh_window_desc *, const void *, unsigned int) */ },
};

static const struct emu_hl_field fields[] = {
	{ 2, 0, 0, 0, { 0, 0, 0 }, 2602 /* ticks_lo */ },
	{ 2, 0, 0, 0, { 32, 32, 32 }, 2611 /* ticks_hi */ },
	{ 2, 0, 0, 0, { 64, 64, 64 }, 2620 /* frames_lo */ },
	{ 2, 0, 0, 0, { 96, 96, 96 }, 2630 /* frames_hi */ },
	{ 2, 0, 0, 0, { 128, 128, 128 }, 2640 /* consumed_lo */ },
	{ 2, 0, 0, 0, { 160, 160, 160 }, 2652 /* consumed_hi */ },
	{ 2, 0, 0, 0, { 192, 192, 192 }, 2664 /* rate_hz */ },
	{ 2, 0, 0, 0, { 224, 224, 224 }, 2672 /* period_frames */ },
	{ 2, 0, 0, 0, { 256, 256, 256 }, 2686 /* latency_frames */ },
	{ 2, 0, 0, 0, { 288, 288, 288 }, 2701 /* timebase_numer */ },
	{ 2, 0, 0, 0, { 320, 320, 320 }, 2716 /* timebase_denom */ },
	{ 2, 0, 0, 0, { 352, 352, 352 }, 2731 /* underruns */ },
	{ 2, 0, 0, 0, { 0, 0, 0 }, 2741 /* flags */ },
	{ 2, 0, 0, 0, { 32, 32, 32 }, 2664 /* rate_hz */ },
	{ 2, 0, 0, 0, { 64, 64, 64 }, 2672 /* period_frames */ },
	{ 2, 0, 0, 0, { 96, 96, 96 }, 2686 /* latency_frames */ },
	{ 2, 0, 0, 0, { 128, 128, 128 }, 2747 /* generation */ },
	{ 2, 0, 0, 0, { 0, 0, 0 }, 2758 /* channels */ },
	{ 2, 0, 0, 0, { 32, 32, 32 }, 2767 /* format */ },
	{ 2, 0, 0, 0, { 64, 64, 64 }, 2741 /* flags */ },
	{ 2, 0, 0, 0, { 96, 96, 96 }, 2774 /* latency_us */ },
	{ 2, 0, 0, 0, { 128, 128, 128 }, 2785 /* ring_frames */ },
	{ 2, 0, 0, 0, { 160, 160, 160 }, 2664 /* rate_hz */ },
	{ 2, 0, 0, 0, { 192, 192, 192 }, 2672 /* period_frames */ },
	{ 2, 0, 0, 0, { 0, 0, 0 }, 2797 /* type */ },
	{ 2, 0, 0, 0, { 32, 32, 32 }, 2741 /* flags */ },
	{ 1, 0, 0, 0, { 64, 64, 64 }, 2802 /* x */ },
	{ 1, 0, 0, 0, { 96, 96, 96 }, 2804 /* y */ },
	{ 2, 0, 0, 0, { 128, 128, 128 }, 2806 /* code */ },
	{ 2, 0, 0, 0, { 160, 160, 160 }, 2811 /* mods */ },
	{ 2, 0, 0, 0, { 192, 192, 192 }, 2816 /* time_lo */ },
	{ 2, 0, 0, 0, { 224, 224, 224 }, 2824 /* time_hi */ },
	{ 2, 0, 0, 0, { 0, 0, 0 }, 2832 /* w */ },
	{ 2, 0, 0, 0, { 32, 32, 32 }, 2834 /* h */ },
	{ 2, 0, 0, 0, { 64, 64, 64 }, 2836 /* stride_px */ },
	{ 2, 0, 0, 0, { 96, 96, 96 }, 2846 /* scale_pct */ },
	{ 2, 0, 0, 0, { 128, 128, 128 }, 2741 /* flags */ },
	{ 1, 0, 0, 0, { 0, 0, 0 }, 2802 /* x */ },
	{ 1, 0, 0, 0, { 32, 32, 32 }, 2804 /* y */ },
	{ 1, 0, 0, 0, { 64, 64, 64 }, 2832 /* w */ },
	{ 1, 0, 0, 0, { 96, 96, 96 }, 2834 /* h */ },
	{ 1, 0, 0, 0, { 0, 0, 0 }, 2802 /* x */ },
	{ 1, 0, 0, 0, { 32, 32, 32 }, 2804 /* y */ },
	{ 2, 0, 0, 0, { 64, 64, 64 }, 2832 /* w */ },
	{ 2, 0, 0, 0, { 96, 96, 96 }, 2834 /* h */ },
	{ 2, 0, 0, 0, { 128, 128, 128 }, 2846 /* scale_pct */ },
	{ 2, 0, 0, 0, { 160, 160, 160 }, 2856 /* refresh_mhz */ },
	{ 1, 0, 0, 0, { 192, 192, 192 }, 2868 /* vis_x */ },
	{ 1, 0, 0, 0, { 224, 224, 224 }, 2874 /* vis_y */ },
	{ 2, 0, 0, 0, { 256, 256, 256 }, 2880 /* vis_w */ },
	{ 2, 0, 0, 0, { 288, 288, 288 }, 2886 /* vis_h */ },
	{ 2, 0, 0, 0, { 0, 0, 0 }, 2892 /* pidversion_lo */ },
	{ 2, 0, 0, 0, { 32, 32, 32 }, 2906 /* pidversion_hi */ },
	{ 2, 0, 0, 0, { 64, 64, 64 }, 2920 /* win */ },
	{ 2, 0, 0, 0, { 0, 0, 0 }, 2924 /* n_planes */ },
	{ 50, 0, 0, 0, { 32, 32, 32 }, 2933 /* dst_offset */ },
	{ 50, 0, 0, 0, { 128, 128, 128 }, 2944 /* bytes_per_row */ },
	{ 2, 0, 0, 0, { 0, 0, 0 }, 2958 /* codec */ },
	{ 2, 0, 0, 0, { 32, 32, 32 }, 2832 /* w */ },
	{ 2, 0, 0, 0, { 64, 64, 64 }, 2834 /* h */ },
	{ 2, 0, 0, 0, { 96, 96, 96 }, 2964 /* out_format */ },
	{ 2, 0, 0, 0, { 128, 128, 128 }, 2741 /* flags */ },
	{ 2, 0, 0, 0, { 160, 160, 160 }, 2975 /* ring_bytes */ },
	{ 2, 0, 0, 0, { 192, 192, 192 }, 2986 /* slots */ },
	{ 2, 0, 0, 0, { 0, 0, 0 }, 2992 /* kind */ },
	{ 2, 0, 0, 0, { 32, 32, 32 }, 2997 /* slot */ },
	{ 1, 0, 0, 0, { 64, 64, 64 }, 3002 /* status */ },
	{ 1, 0, 0, 0, { 96, 96, 96 }, 3009 /* host_status */ },
	{ 2, 0, 0, 0, { 128, 128, 128 }, 2741 /* flags */ },
	{ 2, 0, 0, 0, { 160, 160, 160 }, 3021 /* pts_lo */ },
	{ 2, 0, 0, 0, { 192, 192, 192 }, 3028 /* pts_hi */ },
	{ 2, 0, 0, 0, { 224, 224, 224 }, 3035 /* dur_lo */ },
	{ 2, 0, 0, 0, { 256, 256, 256 }, 3042 /* dur_hi */ },
	{ 2, 0, 0, 0, { 288, 288, 288 }, 3049 /* timescale */ },
	{ 2, 0, 0, 0, { 320, 320, 320 }, 3059 /* token_lo */ },
	{ 2, 0, 0, 0, { 352, 352, 352 }, 3068 /* token_hi */ },
	{ 2, 0, 0, 0, { 384, 384, 384 }, 2832 /* w */ },
	{ 2, 0, 0, 0, { 416, 416, 416 }, 2834 /* h */ },
	{ 2, 0, 0, 0, { 448, 448, 448 }, 3077 /* pixel_format */ },
	{ 2, 0, 0, 0, { 480, 480, 480 }, 3090 /* cicp_primaries */ },
	{ 2, 0, 0, 0, { 512, 512, 512 }, 3105 /* cicp_transfer */ },
	{ 2, 0, 0, 0, { 544, 544, 544 }, 3119 /* cicp_matrix */ },
	{ 2, 0, 0, 0, { 576, 576, 576 }, 3131 /* full_range */ },
	{ 2, 0, 0, 0, { 608, 608, 608 }, 2924 /* n_planes */ },
	{ 50, 0, 0, 0, { 640, 640, 640 }, 3142 /* plane_offset */ },
	{ 50, 0, 0, 0, { 736, 736, 736 }, 3155 /* plane_bytes_per_row */ },
	{ 50, 0, 0, 0, { 832, 832, 832 }, 3175 /* plane_height */ },
	{ 2, 0, 0, 0, { 0, 0, 0 }, 3188 /* len */ },
	{ 2, 0, 0, 0, { 32, 32, 32 }, 2741 /* flags */ },
	{ 2, 0, 0, 0, { 64, 64, 64 }, 3021 /* pts_lo */ },
	{ 2, 0, 0, 0, { 96, 96, 96 }, 3028 /* pts_hi */ },
	{ 2, 0, 0, 0, { 128, 128, 128 }, 3192 /* dts_lo */ },
	{ 2, 0, 0, 0, { 160, 160, 160 }, 3199 /* dts_hi */ },
	{ 2, 0, 0, 0, { 192, 192, 192 }, 3035 /* dur_lo */ },
	{ 2, 0, 0, 0, { 224, 224, 224 }, 3042 /* dur_hi */ },
	{ 2, 0, 0, 0, { 256, 256, 256 }, 3049 /* timescale */ },
	{ 2, 0, 0, 0, { 288, 288, 288 }, 3059 /* token_lo */ },
	{ 2, 0, 0, 0, { 320, 320, 320 }, 3068 /* token_hi */ },
	{ 1, 0, 0, 0, { 0, 0, 0 }, 2802 /* x */ },
	{ 1, 0, 0, 0, { 32, 32, 32 }, 2804 /* y */ },
	{ 2, 0, 0, 0, { 64, 64, 64 }, 2832 /* w */ },
	{ 2, 0, 0, 0, { 96, 96, 96 }, 2834 /* h */ },
	{ 2, 0, 0, 0, { 128, 128, 128 }, 3206 /* max_w */ },
	{ 2, 0, 0, 0, { 160, 160, 160 }, 3212 /* max_h */ },
	{ 2, 0, 0, 0, { 192, 192, 192 }, 3218 /* style */ },
	{ 2, 0, 0, 0, { 224, 224, 224 }, 2846 /* scale_pct */ },
	{ 2, 0, 0, 0, { 256, 256, 256 }, 3224 /* pixel_order */ },
	{ 2, 0, 0, 0, { 288, 288, 288 }, 3236 /* alpha */ },
};

static const uint16_t params[] = {
	2, 2, 3, 2, 2, 2, 7, 2, 10, 12, 2, 2, 14, 2, 12, 2,
	2, 17, 2, 2, 12, 2, 2, 12, 12, 12, 2, 2, 2, 12, 2, 2,
	23, 2, 2, 2, 2, 12, 12, 12, 2, 2, 28, 2, 2, 2, 30, 17,
	2, 33, 2, 2, 2, 14, 2, 2, 12, 12, 12, 2, 2, 38, 2, 2,
	2, 2, 2, 2, 2, 42, 23, 2, 42, 14, 2, 2, 12, 12, 12, 2,
	2, 2, 2, 2, 2, 14, 2, 48, 2, 53, 17, 2, 12, 2, 2, 2,
	2, 2, 2, 2, 58, 2, 2, 2, 61, 17, 2, 2, 2, 65, 12, 2,
	2, 2, 65, 17, 2,
};

static const struct emu_hl_ann anns[] = {
	{ 3, EMU_HL_A_OUT, 0 },
	{ 2, EMU_HL_A_OUT, 0 },
	{ 2, EMU_HL_A_INOUT, 0 },
	{ 3, EMU_HL_A_OUT, 0 },
	{ 3, EMU_HL_A_OUT, 0 },
	{ 3, EMU_HL_A_COUNT_ARG, 4 },
	{ 5, EMU_HL_A_OUT, 0 },
	{ 3, EMU_HL_A_COUNT_ARG, 4 },
	{ 6, EMU_HL_A_OUT, 0 },
	{ 3, EMU_HL_A_OUT, 0 },
	{ 4, EMU_HL_A_OUT, 0 },
	{ 5, EMU_HL_A_OUT, 0 },
	{ 3, EMU_HL_A_OUT, 0 },
	{ 5, EMU_HL_A_OUT, 0 },
	{ 6, EMU_HL_A_OUT, 0 },
	{ 7, EMU_HL_A_OUT, 0 },
	{ 3, EMU_HL_A_OUT, 0 },
	{ 4, EMU_HL_A_COUNT_ARG, 5 },
	{ 6, EMU_HL_A_COUNT_ARG, 7 },
	{ 3, EMU_HL_A_OUT, 0 },
	{ 3, EMU_HL_A_COUNT_ARG, 4 },
	{ 6, EMU_HL_A_OUT, 0 },
	{ 7, EMU_HL_A_OUT, 0 },
	{ 8, EMU_HL_A_OUT, 0 },
	{ 3, EMU_HL_A_OUT, 0 },
	{ 3, EMU_HL_A_OUT, 0 },
	{ 3, EMU_HL_A_COUNT_ARG, 4 },
	{ 6, EMU_HL_A_OUT, 0 },
	{ 7, EMU_HL_A_OUT, 0 },
	{ 8, EMU_HL_A_OUT, 0 },
	{ 4, EMU_HL_A_OUT, 0 },
	{ 4, EMU_HL_A_COUNT_ARG, 5 },
	{ 3, EMU_HL_A_COUNT_ARG, 4 },
	{ 5, EMU_HL_A_OUT, 0 },
	{ 3, EMU_HL_A_OUT, 0 },
	{ 4, EMU_HL_A_COUNT_ARG, 5 },
	{ 3, EMU_HL_A_OUT, 0 },
	{ 5, EMU_HL_A_COUNT_ARG, 6 },
};

static const struct emu_hl_named named[] = {
	{ 0, 0 },
};

static const struct emu_hl_func funcs[] = {
	{ 3242 /* dh_audio_clock */, 0, 0, 1 },
	{ 3257 /* dh_audio_close */, 5, 1, 0 },
	{ 3272 /* dh_audio_get_device */, 6, 1, 1 },
	{ 3292 /* dh_audio_open */, 9, 2, 2 },
	{ 3306 /* dh_audio_read_offscreen */, 13, 4, 3 },
	{ 3330 /* dh_audio_write */, 16, 7, 2 },
	{ 3345 /* dh_connect */, 19, 9, 3 },
	{ 3356 /* dh_disconnect */, 20, 12, 0 },
	{ 3370 /* dh_doorbell_port */, 21, 12, 1 },
	{ 3387 /* dh_inject_event */, 22, 13, 0 },
	{ 3403 /* dh_map */, 26, 13, 3 },
	{ 3410 /* dh_next_event */, 27, 16, 1 },
	{ 3424 /* dh_present */, 29, 17, 2 },
	{ 3435 /* dh_readback */, 36, 19, 5 },
	{ 3447 /* dh_screen_info */, 37, 24, 1 },
	{ 3462 /* dh_sync */, 40, 25, 0 },
	{ 3470 /* dh_test_inject */, 41, 25, 0 },
	{ 3485 /* dh_test_readback */, 45, 25, 5 },
	{ 3502 /* dh_unmap */, 46, 30, 0 },
	{ 3511 /* dh_vdec_copy_frame */, 47, 30, 2 },
	{ 3530 /* dh_vdec_create */, 52, 32, 2 },
	{ 3545 /* dh_vdec_destroy */, 5, 34, 0 },
	{ 3561 /* dh_vdec_flush */, 56, 34, 0 },
	{ 3575 /* dh_vdec_next */, 57, 34, 1 },
	{ 3588 /* dh_vdec_release */, 46, 35, 0 },
	{ 3604 /* dh_vdec_submit */, 60, 35, 1 },
	{ 3619 /* dh_window_create */, 64, 36, 1 },
	{ 3636 /* dh_window_destroy */, 5, 37, 0 },
	{ 3654 /* dh_window_set */, 68, 37, 1 },
};

const struct emu_hl_library emu_hl_lib_libdarlinghost = {
	"libdarlinghost", "libdarlinghost.dylib", strings,
	types, sizeof(types) / sizeof(types[0]),
	fields, params, anns,
	funcs, sizeof(funcs) / sizeof(funcs[0]),
	named, 0,
};
