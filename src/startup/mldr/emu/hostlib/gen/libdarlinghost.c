// Written by hand in hostlib-gen.py's format from libdarlinghost.hostlib and darlinghost.h (the generator does not run on macOS):
// hostlib_gen_check.py rebuilds it and fails on any difference, so change it with that script's --write.
// The functions libdarlinghost.dylib exports, with their types in the i386, x86_64 and ppc32 ABIs.

#include "../../emu_hostlib.h"

static const char strings[] =
	"\0" "int (unsigned int, unsigned int, dh_audio_clock_t *)\0" "int\0" "unsigned int\0" "dh_audio_clock_t *\0"
	"dh_audio_clock_t\0" "int (unsigned int, unsigned int)\0" "int (unsigned int, dh_audio_desc *, unsigned int *)\0"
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
	"latency_frames\0" "timebase_numer\0" "timebase_denom\0" "underruns\0" "channels\0" "format\0" "flags\0"
	"latency_us\0" "ring_frames\0" "type\0" "x\0" "y\0" "code\0" "mods\0" "time_lo\0" "time_hi\0" "w\0" "h\0"
	"stride_px\0" "scale_pct\0" "refresh_mhz\0" "vis_x\0" "vis_y\0" "vis_w\0" "vis_h\0" "pidversion_lo\0"
	"pidversion_hi\0" "win\0" "n_planes\0" "dst_offset\0" "bytes_per_row\0" "codec\0" "out_format\0" "ring_bytes\0"
	"slots\0" "kind\0" "slot\0" "status\0" "host_status\0" "pts_lo\0" "pts_hi\0" "dur_lo\0" "dur_hi\0" "timescale\0"
	"token_lo\0" "token_hi\0" "pixel_format\0" "cicp_primaries\0" "cicp_transfer\0" "cicp_matrix\0" "full_range\0"
	"plane_offset\0" "plane_bytes_per_row\0" "plane_height\0" "len\0" "dts_lo\0" "dts_hi\0" "max_w\0" "max_h\0" "style\0"
	"pixel_order\0" "alpha\0" "dh_audio_clock\0" "dh_audio_close\0" "dh_audio_open\0" "dh_audio_read_offscreen\0"
	"dh_audio_write\0" "dh_connect\0" "dh_disconnect\0" "dh_doorbell_port\0" "dh_inject_event\0" "dh_map\0"
	"dh_next_event\0" "dh_present\0" "dh_readback\0" "dh_screen_info\0" "dh_sync\0" "dh_test_inject\0"
	"dh_test_readback\0" "dh_unmap\0" "dh_vdec_copy_frame\0" "dh_vdec_create\0" "dh_vdec_destroy\0" "dh_vdec_flush\0"
	"dh_vdec_next\0" "dh_vdec_release\0" "dh_vdec_submit\0" "dh_window_create\0" "dh_window_destroy\0" "dh_window_set\0"
	;

static const struct emu_hl_type types[] = {
	/* 0 */ { EMU_HL_FUNCTION, 0, 1, 0, 3, { 0, 0, 0 }, { 0, 0, 0 }, 1 /* int (unsigned int, unsigned int, dh_audio_clock_t *) */ },
	/* 1 */ { EMU_HL_SINT, EMU_HL_F_SAME, 0, 0, 0, { 4, 4, 4 }, { 4, 4, 4 }, 54 /* int */ },
	/* 2 */ { EMU_HL_UINT, EMU_HL_F_SAME, 0, 0, 0, { 4, 4, 4 }, { 4, 4, 4 }, 58 /* unsigned int */ },
	/* 3 */ { EMU_HL_POINTER, 0, 4, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 71 /* dh_audio_clock_t * */ },
	/* 4 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 0, 12, { 48, 48, 48 }, { 4, 4, 4 }, 90 /* dh_audio_clock_t */ },
	/* 5 */ { EMU_HL_FUNCTION, 0, 1, 3, 2, { 0, 0, 0 }, { 0, 0, 0 }, 107 /* int (unsigned int, unsigned int) */ },
	/* 6 */ { EMU_HL_FUNCTION, 0, 1, 5, 3, { 0, 0, 0 }, { 0, 0, 0 }, 140 /* int (unsigned int, dh_audio_desc *, unsigned int *) */ },
	/* 7 */ { EMU_HL_POINTER, 0, 8, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 192 /* dh_audio_desc * */ },
	/* 8 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 12, 7, { 28, 28, 28 }, { 4, 4, 4 }, 208 /* dh_audio_desc */ },
	/* 9 */ { EMU_HL_POINTER, 0, 2, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 222 /* unsigned int * */ },
	/* 10 */ { EMU_HL_FUNCTION, 0, 1, 8, 5, { 0, 0, 0 }, { 0, 0, 0 }, 237 /* int (unsigned int, unsigned int, void *, unsigned int, unsigned int *) */ },
	/* 11 */ { EMU_HL_POINTER, 0, 12, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 308 /* void * */ },
	/* 12 */ { EMU_HL_VOID, 0, 0, 0, 0, { 0, 0, 0 }, { 0, 0, 0 }, 315 /* void */ },
	/* 13 */ { EMU_HL_FUNCTION, 0, 1, 13, 6, { 0, 0, 0 }, { 0, 0, 0 }, 320 /* int (unsigned int, unsigned int, const void *, unsigned int, unsigned int, unsigned int *) */ },
	/* 14 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 15, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 411 /* const void * */ },
	/* 15 */ { EMU_HL_VOID, 0, 0, 0, 0, { 0, 0, 0 }, { 0, 0, 0 }, 424 /* const void */ },
	/* 16 */ { EMU_HL_FUNCTION, 0, 1, 19, 5, { 0, 0, 0 }, { 0, 0, 0 }, 435 /* int (unsigned int, unsigned int, unsigned int *, unsigned int *, unsigned int *) */ },
	/* 17 */ { EMU_HL_FUNCTION, 0, 1, 24, 1, { 0, 0, 0 }, { 0, 0, 0 }, 516 /* int (unsigned int) */ },
	/* 18 */ { EMU_HL_FUNCTION, 0, 1, 25, 3, { 0, 0, 0 }, { 0, 0, 0 }, 535 /* int (unsigned int, unsigned int, unsigned int *) */ },
	/* 19 */ { EMU_HL_FUNCTION, 0, 1, 28, 3, { 0, 0, 0 }, { 0, 0, 0 }, 584 /* int (unsigned int, unsigned int, const dh_event *) */ },
	/* 20 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 22, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 635 /* const dh_event * */ },
	/* 21 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 19, 8, { 32, 32, 32 }, { 4, 4, 4 }, 652 /* dh_event */ },
	/* 22 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 19, 8, { 32, 32, 32 }, { 4, 4, 4 }, 661 /* const dh_event */ },
	/* 23 */ { EMU_HL_FUNCTION, 0, 1, 31, 7, { 0, 0, 0 }, { 0, 0, 0 }, 676 /* int (unsigned int, unsigned int, unsigned int, unsigned int, unsigned int *, unsigned int *, unsigned int *) */ },
	/* 24 */ { EMU_HL_FUNCTION, 0, 1, 38, 4, { 0, 0, 0 }, { 0, 0, 0 }, 785 /* int (unsigned int, unsigned int, dh_event *, unsigned int) */ },
	/* 25 */ { EMU_HL_POINTER, 0, 21, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 844 /* dh_event * */ },
	/* 26 */ { EMU_HL_FUNCTION, 0, 1, 42, 7, { 0, 0, 0 }, { 0, 0, 0 }, 855 /* int (unsigned int, unsigned int, const dh_present_desc *, const void *, unsigned int, const dh_rect *, unsigned int) */ },
	/* 27 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 29, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 972 /* const dh_present_desc * */ },
	/* 28 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 27, 5, { 20, 20, 20 }, { 4, 4, 4 }, 996 /* dh_present_desc */ },
	/* 29 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 27, 5, { 20, 20, 20 }, { 4, 4, 4 }, 1012 /* const dh_present_desc */ },
	/* 30 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 32, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 1034 /* const dh_rect * */ },
	/* 31 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 32, 4, { 16, 16, 16 }, { 4, 4, 4 }, 1050 /* dh_rect */ },
	/* 32 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 32, 4, { 16, 16, 16 }, { 4, 4, 4 }, 1058 /* const dh_rect */ },
	/* 33 */ { EMU_HL_FUNCTION, 0, 1, 49, 8, { 0, 0, 0 }, { 0, 0, 0 }, 1072 /* int (unsigned int, unsigned int, void *, unsigned int, unsigned int, unsigned int *, unsigned int *, unsigned int *) */ },
	/* 34 */ { EMU_HL_FUNCTION, 0, 1, 57, 3, { 0, 0, 0 }, { 0, 0, 0 }, 1189 /* int (unsigned int, unsigned int, dh_screen_info_t *) */ },
	/* 35 */ { EMU_HL_POINTER, 0, 36, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 1242 /* dh_screen_info_t * */ },
	/* 36 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 36, 10, { 40, 40, 40 }, { 4, 4, 4 }, 1261 /* dh_screen_info_t */ },
	/* 37 */ { EMU_HL_FUNCTION, 0, 1, 60, 6, { 0, 0, 0 }, { 0, 0, 0 }, 1278 /* int (unsigned int, unsigned int, unsigned int, unsigned int, unsigned int, unsigned int) */ },
	/* 38 */ { EMU_HL_FUNCTION, 0, 1, 66, 3, { 0, 0, 0 }, { 0, 0, 0 }, 1367 /* int (unsigned int, const dh_test_target *, const dh_event *) */ },
	/* 39 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 41, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 1428 /* const dh_test_target * */ },
	/* 40 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 46, 3, { 12, 12, 12 }, { 4, 4, 4 }, 1451 /* dh_test_target */ },
	/* 41 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 46, 3, { 12, 12, 12 }, { 4, 4, 4 }, 1466 /* const dh_test_target */ },
	/* 42 */ { EMU_HL_FUNCTION, 0, 1, 69, 8, { 0, 0, 0 }, { 0, 0, 0 }, 1487 /* int (unsigned int, const dh_test_target *, void *, unsigned int, unsigned int, unsigned int *, unsigned int *, unsigned int *) */ },
	/* 43 */ { EMU_HL_FUNCTION, 0, 1, 77, 3, { 0, 0, 0 }, { 0, 0, 0 }, 1614 /* int (unsigned int, unsigned int, unsigned int) */ },
	/* 44 */ { EMU_HL_FUNCTION, 0, 1, 80, 6, { 0, 0, 0 }, { 0, 0, 0 }, 1661 /* int (unsigned int, unsigned int, unsigned int, void *, unsigned int, const dh_plane_layout *) */ },
	/* 45 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 48, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 1755 /* const dh_plane_layout * */ },
	/* 46 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 49, 3, { 28, 28, 28 }, { 4, 4, 4 }, 1779 /* dh_plane_layout */ },
	/* 47 */ { EMU_HL_ARRAY, EMU_HL_F_SAME, 2, 0, 3, { 12, 12, 12 }, { 4, 4, 4 }, 1795 /* unsigned int[3] */ },
	/* 48 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 49, 3, { 28, 28, 28 }, { 4, 4, 4 }, 1811 /* const dh_plane_layout */ },
	/* 49 */ { EMU_HL_FUNCTION, 0, 1, 86, 5, { 0, 0, 0 }, { 0, 0, 0 }, 1833 /* int (unsigned int, const dh_vdec_desc *, const void *, unsigned int, unsigned int *) */ },
	/* 50 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 52, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 1918 /* const dh_vdec_desc * */ },
	/* 51 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 52, 7, { 28, 28, 28 }, { 4, 4, 4 }, 1939 /* dh_vdec_desc */ },
	/* 52 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 52, 7, { 28, 28, 28 }, { 4, 4, 4 }, 1952 /* const dh_vdec_desc */ },
	/* 53 */ { EMU_HL_FUNCTION, 0, 1, 91, 5, { 0, 0, 0 }, { 0, 0, 0 }, 1971 /* int (unsigned int, unsigned int, unsigned int, unsigned int, unsigned int) */ },
	/* 54 */ { EMU_HL_FUNCTION, 0, 1, 96, 4, { 0, 0, 0 }, { 0, 0, 0 }, 2046 /* int (unsigned int, unsigned int, dh_vdec_frame *, unsigned int) */ },
	/* 55 */ { EMU_HL_POINTER, 0, 56, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 2110 /* dh_vdec_frame * */ },
	/* 56 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 59, 23, { 116, 116, 116 }, { 4, 4, 4 }, 2126 /* dh_vdec_frame */ },
	/* 57 */ { EMU_HL_FUNCTION, 0, 1, 100, 6, { 0, 0, 0 }, { 0, 0, 0 }, 2140 /* int (unsigned int, unsigned int, const dh_vdec_record *, const void *, unsigned int, unsigned int) */ },
	/* 58 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 60, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 2239 /* const dh_vdec_record * */ },
	/* 59 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 82, 11, { 44, 44, 44 }, { 4, 4, 4 }, 2262 /* dh_vdec_record */ },
	/* 60 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 82, 11, { 44, 44, 44 }, { 4, 4, 4 }, 2277 /* const dh_vdec_record */ },
	/* 61 */ { EMU_HL_FUNCTION, 0, 1, 106, 3, { 0, 0, 0 }, { 0, 0, 0 }, 2298 /* int (unsigned int, const dh_window_desc *, unsigned int *) */ },
	/* 62 */ { EMU_HL_POINTER, EMU_HL_F_CONST, 64, 0, 0, { 4, 8, 4 }, { 4, 8, 4 }, 2357 /* const dh_window_desc * */ },
	/* 63 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 93, 10, { 40, 40, 40 }, { 4, 4, 4 }, 2380 /* dh_window_desc */ },
	/* 64 */ { EMU_HL_STRUCT, EMU_HL_F_SAME, 0, 93, 10, { 40, 40, 40 }, { 4, 4, 4 }, 2395 /* const dh_window_desc */ },
	/* 65 */ { EMU_HL_FUNCTION, 0, 1, 109, 6, { 0, 0, 0 }, { 0, 0, 0 }, 2416 /* int (unsigned int, unsigned int, unsigned int, const dh_window_desc *, const void *, unsigned int) */ },
};

static const struct emu_hl_field fields[] = {
	{ 2, 0, 0, 0, { 0, 0, 0 }, 2515 /* ticks_lo */ },
	{ 2, 0, 0, 0, { 32, 32, 32 }, 2524 /* ticks_hi */ },
	{ 2, 0, 0, 0, { 64, 64, 64 }, 2533 /* frames_lo */ },
	{ 2, 0, 0, 0, { 96, 96, 96 }, 2543 /* frames_hi */ },
	{ 2, 0, 0, 0, { 128, 128, 128 }, 2553 /* consumed_lo */ },
	{ 2, 0, 0, 0, { 160, 160, 160 }, 2565 /* consumed_hi */ },
	{ 2, 0, 0, 0, { 192, 192, 192 }, 2577 /* rate_hz */ },
	{ 2, 0, 0, 0, { 224, 224, 224 }, 2585 /* period_frames */ },
	{ 2, 0, 0, 0, { 256, 256, 256 }, 2599 /* latency_frames */ },
	{ 2, 0, 0, 0, { 288, 288, 288 }, 2614 /* timebase_numer */ },
	{ 2, 0, 0, 0, { 320, 320, 320 }, 2629 /* timebase_denom */ },
	{ 2, 0, 0, 0, { 352, 352, 352 }, 2644 /* underruns */ },
	{ 2, 0, 0, 0, { 0, 0, 0 }, 2654 /* channels */ },
	{ 2, 0, 0, 0, { 32, 32, 32 }, 2663 /* format */ },
	{ 2, 0, 0, 0, { 64, 64, 64 }, 2670 /* flags */ },
	{ 2, 0, 0, 0, { 96, 96, 96 }, 2676 /* latency_us */ },
	{ 2, 0, 0, 0, { 128, 128, 128 }, 2687 /* ring_frames */ },
	{ 2, 0, 0, 0, { 160, 160, 160 }, 2577 /* rate_hz */ },
	{ 2, 0, 0, 0, { 192, 192, 192 }, 2585 /* period_frames */ },
	{ 2, 0, 0, 0, { 0, 0, 0 }, 2699 /* type */ },
	{ 2, 0, 0, 0, { 32, 32, 32 }, 2670 /* flags */ },
	{ 1, 0, 0, 0, { 64, 64, 64 }, 2704 /* x */ },
	{ 1, 0, 0, 0, { 96, 96, 96 }, 2706 /* y */ },
	{ 2, 0, 0, 0, { 128, 128, 128 }, 2708 /* code */ },
	{ 2, 0, 0, 0, { 160, 160, 160 }, 2713 /* mods */ },
	{ 2, 0, 0, 0, { 192, 192, 192 }, 2718 /* time_lo */ },
	{ 2, 0, 0, 0, { 224, 224, 224 }, 2726 /* time_hi */ },
	{ 2, 0, 0, 0, { 0, 0, 0 }, 2734 /* w */ },
	{ 2, 0, 0, 0, { 32, 32, 32 }, 2736 /* h */ },
	{ 2, 0, 0, 0, { 64, 64, 64 }, 2738 /* stride_px */ },
	{ 2, 0, 0, 0, { 96, 96, 96 }, 2748 /* scale_pct */ },
	{ 2, 0, 0, 0, { 128, 128, 128 }, 2670 /* flags */ },
	{ 1, 0, 0, 0, { 0, 0, 0 }, 2704 /* x */ },
	{ 1, 0, 0, 0, { 32, 32, 32 }, 2706 /* y */ },
	{ 1, 0, 0, 0, { 64, 64, 64 }, 2734 /* w */ },
	{ 1, 0, 0, 0, { 96, 96, 96 }, 2736 /* h */ },
	{ 1, 0, 0, 0, { 0, 0, 0 }, 2704 /* x */ },
	{ 1, 0, 0, 0, { 32, 32, 32 }, 2706 /* y */ },
	{ 2, 0, 0, 0, { 64, 64, 64 }, 2734 /* w */ },
	{ 2, 0, 0, 0, { 96, 96, 96 }, 2736 /* h */ },
	{ 2, 0, 0, 0, { 128, 128, 128 }, 2748 /* scale_pct */ },
	{ 2, 0, 0, 0, { 160, 160, 160 }, 2758 /* refresh_mhz */ },
	{ 1, 0, 0, 0, { 192, 192, 192 }, 2770 /* vis_x */ },
	{ 1, 0, 0, 0, { 224, 224, 224 }, 2776 /* vis_y */ },
	{ 2, 0, 0, 0, { 256, 256, 256 }, 2782 /* vis_w */ },
	{ 2, 0, 0, 0, { 288, 288, 288 }, 2788 /* vis_h */ },
	{ 2, 0, 0, 0, { 0, 0, 0 }, 2794 /* pidversion_lo */ },
	{ 2, 0, 0, 0, { 32, 32, 32 }, 2808 /* pidversion_hi */ },
	{ 2, 0, 0, 0, { 64, 64, 64 }, 2822 /* win */ },
	{ 2, 0, 0, 0, { 0, 0, 0 }, 2826 /* n_planes */ },
	{ 47, 0, 0, 0, { 32, 32, 32 }, 2835 /* dst_offset */ },
	{ 47, 0, 0, 0, { 128, 128, 128 }, 2846 /* bytes_per_row */ },
	{ 2, 0, 0, 0, { 0, 0, 0 }, 2860 /* codec */ },
	{ 2, 0, 0, 0, { 32, 32, 32 }, 2734 /* w */ },
	{ 2, 0, 0, 0, { 64, 64, 64 }, 2736 /* h */ },
	{ 2, 0, 0, 0, { 96, 96, 96 }, 2866 /* out_format */ },
	{ 2, 0, 0, 0, { 128, 128, 128 }, 2670 /* flags */ },
	{ 2, 0, 0, 0, { 160, 160, 160 }, 2877 /* ring_bytes */ },
	{ 2, 0, 0, 0, { 192, 192, 192 }, 2888 /* slots */ },
	{ 2, 0, 0, 0, { 0, 0, 0 }, 2894 /* kind */ },
	{ 2, 0, 0, 0, { 32, 32, 32 }, 2899 /* slot */ },
	{ 1, 0, 0, 0, { 64, 64, 64 }, 2904 /* status */ },
	{ 1, 0, 0, 0, { 96, 96, 96 }, 2911 /* host_status */ },
	{ 2, 0, 0, 0, { 128, 128, 128 }, 2670 /* flags */ },
	{ 2, 0, 0, 0, { 160, 160, 160 }, 2923 /* pts_lo */ },
	{ 2, 0, 0, 0, { 192, 192, 192 }, 2930 /* pts_hi */ },
	{ 2, 0, 0, 0, { 224, 224, 224 }, 2937 /* dur_lo */ },
	{ 2, 0, 0, 0, { 256, 256, 256 }, 2944 /* dur_hi */ },
	{ 2, 0, 0, 0, { 288, 288, 288 }, 2951 /* timescale */ },
	{ 2, 0, 0, 0, { 320, 320, 320 }, 2961 /* token_lo */ },
	{ 2, 0, 0, 0, { 352, 352, 352 }, 2970 /* token_hi */ },
	{ 2, 0, 0, 0, { 384, 384, 384 }, 2734 /* w */ },
	{ 2, 0, 0, 0, { 416, 416, 416 }, 2736 /* h */ },
	{ 2, 0, 0, 0, { 448, 448, 448 }, 2979 /* pixel_format */ },
	{ 2, 0, 0, 0, { 480, 480, 480 }, 2992 /* cicp_primaries */ },
	{ 2, 0, 0, 0, { 512, 512, 512 }, 3007 /* cicp_transfer */ },
	{ 2, 0, 0, 0, { 544, 544, 544 }, 3021 /* cicp_matrix */ },
	{ 2, 0, 0, 0, { 576, 576, 576 }, 3033 /* full_range */ },
	{ 2, 0, 0, 0, { 608, 608, 608 }, 2826 /* n_planes */ },
	{ 47, 0, 0, 0, { 640, 640, 640 }, 3044 /* plane_offset */ },
	{ 47, 0, 0, 0, { 736, 736, 736 }, 3057 /* plane_bytes_per_row */ },
	{ 47, 0, 0, 0, { 832, 832, 832 }, 3077 /* plane_height */ },
	{ 2, 0, 0, 0, { 0, 0, 0 }, 3090 /* len */ },
	{ 2, 0, 0, 0, { 32, 32, 32 }, 2670 /* flags */ },
	{ 2, 0, 0, 0, { 64, 64, 64 }, 2923 /* pts_lo */ },
	{ 2, 0, 0, 0, { 96, 96, 96 }, 2930 /* pts_hi */ },
	{ 2, 0, 0, 0, { 128, 128, 128 }, 3094 /* dts_lo */ },
	{ 2, 0, 0, 0, { 160, 160, 160 }, 3101 /* dts_hi */ },
	{ 2, 0, 0, 0, { 192, 192, 192 }, 2937 /* dur_lo */ },
	{ 2, 0, 0, 0, { 224, 224, 224 }, 2944 /* dur_hi */ },
	{ 2, 0, 0, 0, { 256, 256, 256 }, 2951 /* timescale */ },
	{ 2, 0, 0, 0, { 288, 288, 288 }, 2961 /* token_lo */ },
	{ 2, 0, 0, 0, { 320, 320, 320 }, 2970 /* token_hi */ },
	{ 1, 0, 0, 0, { 0, 0, 0 }, 2704 /* x */ },
	{ 1, 0, 0, 0, { 32, 32, 32 }, 2706 /* y */ },
	{ 2, 0, 0, 0, { 64, 64, 64 }, 2734 /* w */ },
	{ 2, 0, 0, 0, { 96, 96, 96 }, 2736 /* h */ },
	{ 2, 0, 0, 0, { 128, 128, 128 }, 3108 /* max_w */ },
	{ 2, 0, 0, 0, { 160, 160, 160 }, 3114 /* max_h */ },
	{ 2, 0, 0, 0, { 192, 192, 192 }, 3120 /* style */ },
	{ 2, 0, 0, 0, { 224, 224, 224 }, 2748 /* scale_pct */ },
	{ 2, 0, 0, 0, { 256, 256, 256 }, 3126 /* pixel_order */ },
	{ 2, 0, 0, 0, { 288, 288, 288 }, 3138 /* alpha */ },
};

static const uint16_t params[] = {
	2, 2, 3, 2, 2, 2, 7, 9, 2, 2, 11, 2, 9, 2, 2, 14,
	2, 2, 9, 2, 2, 9, 9, 9, 2, 2, 2, 9, 2, 2, 20, 2,
	2, 2, 2, 9, 9, 9, 2, 2, 25, 2, 2, 2, 27, 14, 2, 30,
	2, 2, 2, 11, 2, 2, 9, 9, 9, 2, 2, 35, 2, 2, 2, 2,
	2, 2, 2, 39, 20, 2, 39, 11, 2, 2, 9, 9, 9, 2, 2, 2,
	2, 2, 2, 11, 2, 45, 2, 50, 14, 2, 9, 2, 2, 2, 2, 2,
	2, 2, 55, 2, 2, 2, 58, 14, 2, 2, 2, 62, 9, 2, 2, 2,
	62, 14, 2,
};

static const struct emu_hl_ann anns[] = {
	{ 3, EMU_HL_A_OUT, 0 },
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
	{ 3144 /* dh_audio_clock */, 0, 0, 1 },
	{ 3159 /* dh_audio_close */, 5, 1, 0 },
	{ 3174 /* dh_audio_open */, 6, 1, 2 },
	{ 3188 /* dh_audio_read_offscreen */, 10, 3, 3 },
	{ 3212 /* dh_audio_write */, 13, 6, 2 },
	{ 3227 /* dh_connect */, 16, 8, 3 },
	{ 3238 /* dh_disconnect */, 17, 11, 0 },
	{ 3252 /* dh_doorbell_port */, 18, 11, 1 },
	{ 3269 /* dh_inject_event */, 19, 12, 0 },
	{ 3285 /* dh_map */, 23, 12, 3 },
	{ 3292 /* dh_next_event */, 24, 15, 1 },
	{ 3306 /* dh_present */, 26, 16, 2 },
	{ 3317 /* dh_readback */, 33, 18, 5 },
	{ 3329 /* dh_screen_info */, 34, 23, 1 },
	{ 3344 /* dh_sync */, 37, 24, 0 },
	{ 3352 /* dh_test_inject */, 38, 24, 0 },
	{ 3367 /* dh_test_readback */, 42, 24, 5 },
	{ 3384 /* dh_unmap */, 43, 29, 0 },
	{ 3393 /* dh_vdec_copy_frame */, 44, 29, 2 },
	{ 3412 /* dh_vdec_create */, 49, 31, 2 },
	{ 3427 /* dh_vdec_destroy */, 5, 33, 0 },
	{ 3443 /* dh_vdec_flush */, 53, 33, 0 },
	{ 3457 /* dh_vdec_next */, 54, 33, 1 },
	{ 3470 /* dh_vdec_release */, 43, 34, 0 },
	{ 3486 /* dh_vdec_submit */, 57, 34, 1 },
	{ 3501 /* dh_window_create */, 61, 35, 1 },
	{ 3518 /* dh_window_destroy */, 5, 36, 0 },
	{ 3536 /* dh_window_set */, 65, 36, 1 },
};

const struct emu_hl_library emu_hl_lib_libdarlinghost = {
	"libdarlinghost", "libdarlinghost.dylib", strings,
	types, sizeof(types) / sizeof(types[0]),
	fields, params, anns,
	funcs, sizeof(funcs) / sizeof(funcs[0]),
	named, 0,
};
