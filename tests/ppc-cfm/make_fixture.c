/* SPDX-License-Identifier: GPL-3.0-only */
/* make_fixture <name> <out.pef>: writes one fixture of fixture.h (or toolbox-first, of fixture_first.h, mace, of fixture_mace.h, carbonlib, of fixture_carbonlib.h, internetconfig and internetconfig-icap, of fixture_internetconfig.h, cfrgdisk and cfrgdisk-rsrc, of fixture_cfrgdisk.h, quesa, of fixture_quesa.h, rave, of fixture_rave.h, bundle, of fixture_bundle.h, port, of fixture_port.h, window, of fixture_window.h, winrecord, of fixture_winrecord.h, winlist, of fixture_winlist.h, ctlrecord, of fixture_ctlrecord.h, cwtitle, of fixture_cwtitle.h, shortframe, of fixture_shortframe.h, window-update, of fixture_window_update.h, wincoords, of fixture_wincoords.h, sysres, of fixture_sysres.h, cdef, of fixture_cdef.h, ldef, of fixture_ldef.h, wdef, of fixture_wdef.h, alert, of fixture_alert.h, stdfile, of fixture_stdfile.h, screenmode, of fixture_screenmode.h, depthkeep, of fixture_depthkeep.h, mbar, of fixture_mbar.h, sane68k, of fixture_sane68k.h, lowmem68k, of fixture_lowmem68k.h, menus, of fixture_menus.h, fontlist, of fixture_fontlist.h, vbl and vbl-rd, of fixture_vbl.h, qtmovie, of fixture_qtmovie.h, or volsize-carbon and volsize-classic, of fixture_volsize.h, appfiles, of fixture_appfiles.h, odoc, of fixture_odoc.h) to a file. */
#include <stdio.h>
#include <string.h>

#include "fixture.h"
#include "fixture_first.h"
#include "fixture_alert.h"
#include "fixture_bundle.h"
#include "fixture_cdef.h"
#include "fixture_ldef.h"
#include "fixture_wdef.h"
#include "fixture_curapref.h"
#include "fixture_fcb.h"
#include "fixture_own.h"
#include "fixture_auxwin.h"
#include "fixture_drvq.h"
#include "fixture_heap.h"
#include "fixture_fileold.h"
#include "fixture_vbl.h"
#include "fixture_appfiles.h"
#include "fixture_volsize.h"
#include "fixture_odoc.h"
#include "fixture_mace.h"
#include "fixture_mbar.h"
#include "fixture_sane68k.h"
#include "fixture_lowmem68k.h"
#include "fixture_menus.h"
#include "fixture_fontlist.h"
#include "fixture_carbonlib.h"
#include "fixture_internetconfig.h"
#include "fixture_cfrgdisk.h"
#include "fixture_quesa.h"
#include "fixture_qtmovie.h"
#include "fixture_rave.h"
#include "fixture_port.h"
#include "fixture_screenmode.h"
#include "fixture_depthkeep.h"
#include "fixture_stdfile.h"
#include "fixture_sysres.h"
#include "fixture_wincoords.h"
#include "fixture_window.h"
#include "fixture_window_update.h"
#include "fixture_quitres.h"
#include "fixture_applibs.h"
#include "fixture_winrecord.h"
#include "fixture_winlist.h"
#include "fixture_ctlrecord.h"
#include "fixture_cwtitle.h"
#include "fixture_cforms.h"
#include "fixture_shortframe.h"
#include "fixture_osa.h"
#include "fixture_upps.h"

int main(int argc, char **argv)
{
	uint8_t b[FX_MAX];
	size_t len;
	FILE *f;

	if (argc != 3) {
		fprintf(stderr, "usage: make_fixture <hello|lifecycle|init-fails|missing-lib|missing-sym|weak-lib|setjmp|foreign-range|foreign-key|slots|toolbox-first|mace|carbonlib|internetconfig|internetconfig-icap|cfrgdisk|cfrgdisk-rsrc|quesa|rave|bundle|port|window|winrecord|winlist|ctlrecord|cwtitle|cforms|cforms-files|shortframe|osa|upps|window-update|wincoords|sysres|cdef|ldef|wdef|fcb|own|drvq|heap|vbl|vbl-rd|auxwin|alert|stdfile|screenmode|depthkeep|mbar|sane68k|lowmem68k|menus|fontlist|fileold|qtmovie|curapref|volsize-carbon|volsize-classic|appfiles|odoc|quitres-exit|quitres-return|quitres-crash> <out.pef>\n");
		return 2;
	}
	/* larger than the others, and with a second file */
	if (strcmp(argv[1], "fileold") == 0) {
		if (!fx_fileold(argv[2])) {
			fprintf(stderr, "make_fixture: cannot write %s\n", argv[2]);
			return 1;
		}
		return 0;
	}
	/* a folder of files */
	if (strcmp(argv[1], "applibs") == 0) {
		if (!fx_applibs(argv[2])) {
			fprintf(stderr, "make_fixture: cannot write %s\n", argv[2]);
			return 1;
		}
		return 0;
	}
	if (strcmp(argv[1], "toolbox-first") == 0)
		len = fx_toolbox_first(b);
	else if (strcmp(argv[1], "quitres-exit") == 0)
		len = fx_quitres(b, FXQR_EXIT);
	else if (strcmp(argv[1], "quitres-return") == 0)
		len = fx_quitres(b, FXQR_RETURN);
	else if (strcmp(argv[1], "quitres-crash") == 0)
		len = fx_quitres(b, FXQR_CRASH);
	else if (strcmp(argv[1], "volsize-carbon") == 0)
		len = fx_volsize(b, "CarbonLib");
	else if (strcmp(argv[1], "volsize-classic") == 0)
		len = fx_volsize(b, "InterfaceLib");
	else if (strcmp(argv[1], "mace") == 0)
		len = fx_mace(b);
	else if (strcmp(argv[1], "carbonlib") == 0)
		len = fx_carbonlib(b);
	else if (strcmp(argv[1], "internetconfig") == 0)
		len = fx_internetconfig(b, "InternetConfigLib");
	else if (strcmp(argv[1], "internetconfig-icap") == 0)
		len = fx_internetconfig(b, "ICAp;InternetConfigLib");
	else if (strcmp(argv[1], "cfrgdisk") == 0) {
		uint32_t app_length, part_offset, part_length;

		len = fxcd_data_fork(b, sizeof b, &app_length, &part_offset, &part_length);
	} else if (strcmp(argv[1], "cfrgdisk-rsrc") == 0)
		len = fxcd_resource_fork(b);
	else if (strcmp(argv[1], "quesa") == 0)
		len = fx_quesa(b);
	else if (strcmp(argv[1], "qtmovie") == 0)
		len = fx_qtmovie(b);
	else if (strcmp(argv[1], "rave") == 0)
		len = fx_rave(b);
	else if (strcmp(argv[1], "bundle") == 0)
		len = fx_bundle(b);
	else if (strcmp(argv[1], "window") == 0)
		len = fx_window(b);
	else if (strcmp(argv[1], "winrecord") == 0)
		len = fx_winrecord(b, sizeof b);
	else if (strcmp(argv[1], "winlist") == 0)
		len = fx_winlist(b, sizeof b);
	else if (strcmp(argv[1], "ctlrecord") == 0)
		len = fx_ctlrecord(b, sizeof b);
	else if (strcmp(argv[1], "osa") == 0)
		len = fx_osa(b);
	else if (strcmp(argv[1], "upps") == 0)
		len = fx_upps(b);
	else if (strcmp(argv[1], "shortframe") == 0)
		len = fx_shortframe(b, sizeof b);
	else if (strcmp(argv[1], "cwtitle") == 0)
		len = fx_cwtitle(b, sizeof b);
	else if (strcmp(argv[1], "cforms") == 0)
		len = fx_cforms(b, sizeof b);
	else if (strcmp(argv[1], "cforms-files") == 0)
		len = fx_cforms_files(b, sizeof b);
	else if (strcmp(argv[1], "window-update") == 0)
		len = fx_window_update(b);
	else if (strcmp(argv[1], "wincoords") == 0)
		len = fx_wincoords(b);
	else if (strcmp(argv[1], "sysres") == 0)
		len = fx_sysres(b);
	else if (strcmp(argv[1], "alert") == 0)
		len = fx_alert(b);
	else if (strcmp(argv[1], "curapref") == 0)
		len = fx_curapref(b);
	else if (strcmp(argv[1], "own") == 0)
		len = fx_macbin(b);
	else if (strcmp(argv[1], "fcb") == 0)
		len = fx_fcb(b);
	else if (strcmp(argv[1], "drvq") == 0)
		len = fx_drvq(b);
	else if (strcmp(argv[1], "heap") == 0)
		len = fx_heap(b);
	else if (strcmp(argv[1], "vbl") == 0)
		len = fx_vbl(b, 0);
	else if (strcmp(argv[1], "vbl-rd") == 0)
		len = fx_vbl(b, 1);
	else if (strcmp(argv[1], "appfiles") == 0)
		len = fx_appfiles(b);
	else if (strcmp(argv[1], "odoc") == 0)
		len = fx_odoc(b);
	else if (strcmp(argv[1], "auxwin") == 0)
		len = fx_auxwin(b);
	else if (strcmp(argv[1], "cdef") == 0)
		len = fx_cdef(b);
	else if (strcmp(argv[1], "ldef") == 0)
		len = fx_ldef(b);
	else if (strcmp(argv[1], "wdef") == 0)
		len = fx_wdef(b);
	else if (strcmp(argv[1], "stdfile") == 0)
		len = fx_stdfile(b);
	else if (strcmp(argv[1], "screenmode") == 0)
		len = fx_screenmode(b);
	else if (strcmp(argv[1], "depthkeep") == 0)
		len = fx_depthkeep(b);
	else if (strcmp(argv[1], "sane68k") == 0)
		len = fx_sane68k(b);
	else if (strcmp(argv[1], "lowmem68k") == 0)
		len = fx_lowmem68k(b);
	else if (strcmp(argv[1], "mbar") == 0)
		len = fx_mbar(b);
	else if (strcmp(argv[1], "menus") == 0)
		len = fx_menus(b);
	else if (strcmp(argv[1], "fontlist") == 0)
		len = fx_fontlist(b);
	else if (strcmp(argv[1], "port") == 0) {
		unsigned bctrl[FXP_STEPS];

		len = fx_port(b, bctrl);
	}
	else
		len = fixture_build(argv[1], b, sizeof b);
	if (len == 0) {
		fprintf(stderr, "make_fixture: unknown fixture \"%s\"\n", argv[1]);
		return 1;
	}
	f = fopen(argv[2], "wb");
	if (f == NULL || fwrite(b, 1, len, f) != len || fclose(f) != 0) {
		fprintf(stderr, "make_fixture: cannot write %s\n", argv[2]);
		return 1;
	}
	return 0;
}
