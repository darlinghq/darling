/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The movie resource fixture: a PEF application that imports the Movie Toolbox from QuickTimeLib plays the movie resource of the file
   "qtm.mov" of its default directory (Inside Macintosh: QuickTime): EnterMovies, OpenMovieFile with fsCurPerm, NewMovieFromFile with
   resource ID 0 and newMovieActive, the movie's duration and time scale, LoadMovieIntoRam, the active state and the volume,
   CloseMovieFile, and then StartMovie and MoviesTask until IsMovieDone. It writes the 16 words of results to file 1 with StdCLib's write
   (words of the guest's big-endian order; an OSErr is in the low halfword, a Boolean in the low byte):
     0 EnterMovies        1 OpenMovieFile           2 NewMovieFromFile      3 the resource ID returned
     4 GetMovieDuration   5 GetMovieTimeScale       6 LoadMovieIntoRam      7 GetMovieActive
     8 GetMovieVolume after SetMovieVolume(0x82)    9 GetMoviesError       10 CloseMovieFile
    11 GetMovieTime before StartMovie              12 GetMovieTime at the end   13 IsMovieDone
    14 GetMovieActive after SetMovieActive(false)  15 GetMoviesError after DisposeMovie
   It returns 0 if write wrote all of it. tests/ppc-cfm/check_qtmovie_pef.sh makes the file and checks the values. Built like
   fixture_drvq.h. */
#ifndef FIXTURE_QTMOVIE_H
#define FIXTURE_QTMOVIE_H

#include "fixture.h"

enum {
	FXQT_MAX = FX_MAX,
	FXQT_IMPORTS = 19,
	FXQT_SLOTS_AT = 8,
	FXQT_SPEC_AT = 88,      /* FSSpec: vRefNum 0, parID 0, the name */
	FXQT_MOVIE_AT = 160,
	FXQT_REFNUM_AT = 164,
	FXQT_RESID_AT = 166,
	FXQT_OUT_AT = 168, FXQT_OUT_LEN = 64,
	FXQT_DATA_LEN = FXQT_OUT_AT + FXQT_OUT_LEN,
	FXQT_OP_LHA = 42, FXQT_OP_STH = 44,
	FXQT_I_ENTER = 0, FXQT_I_OPEN, FXQT_I_NEW, FXQT_I_DURATION, FXQT_I_SCALE, FXQT_I_LOAD, FXQT_I_SETACTIVE, FXQT_I_GETACTIVE,
	FXQT_I_SETVOLUME, FXQT_I_GETVOLUME, FXQT_I_ERROR, FXQT_I_CLOSE, FXQT_I_START, FXQT_I_TASK, FXQT_I_DONE, FXQT_I_TIME,
	FXQT_I_DISPOSE, FXQT_I_EXIT, FXQT_I_WRITE,
};

static void fxqt_call(struct fx_asm *a, unsigned import)
{
	fx_call(a, FXQT_SLOTS_AT + 4 * import);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

static void fxqt_li(struct fx_asm *a, unsigned rt, int value)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 0, value));
}

/* r3 = the movie */
static void fxqt_movie(struct fx_asm *a)
{
	fx_emit(a, fx_d(FX_OP_LWZ, 3, 2, FXQT_MOVIE_AT));
}

static void fxqt_keep(struct fx_asm *a, unsigned index)
{
	fx_emit(a, fx_d(FX_OP_STW, 3, 2, FXQT_OUT_AT + 4 * (int)index));
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_qtmovie(uint8_t *b)
{
	static const char *const names[FXQT_IMPORTS] = {
		"EnterMovies", "OpenMovieFile", "NewMovieFromFile", "GetMovieDuration", "GetMovieTimeScale", "LoadMovieIntoRam",
		"SetMovieActive", "GetMovieActive", "SetMovieVolume", "GetMovieVolume", "GetMoviesError", "CloseMovieFile",
		"StartMovie", "MoviesTask", "IsMovieDone", "GetMovieTime", "DisposeMovie", "ExitMovies", "write"
	};
	static const char file[] = "qtm.mov";
	struct fx_asm a;
	uint8_t *data;
	unsigned loop, back;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fxqt_call(&a, FXQT_I_ENTER);
	fxqt_keep(&a, 0);
	/* OpenMovieFile(&spec, &refnum, fsCurPerm) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXQT_SPEC_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXQT_REFNUM_AT));
	fxqt_li(&a, 5, 0);
	fxqt_call(&a, FXQT_I_OPEN);
	fxqt_keep(&a, 1);
	/* NewMovieFromFile(&movie, refnum, &resId, NULL, newMovieActive, NULL) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXQT_MOVIE_AT));
	fx_emit(&a, fx_d(FXQT_OP_LHA, 4, 2, FXQT_REFNUM_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 2, FXQT_RESID_AT));
	fxqt_li(&a, 6, 0);
	fxqt_li(&a, 7, 1);
	fxqt_li(&a, 8, 0);
	fxqt_call(&a, FXQT_I_NEW);
	fxqt_keep(&a, 2);
	fx_emit(&a, fx_d(FXQT_OP_LHA, 3, 2, FXQT_RESID_AT));
	fxqt_keep(&a, 3);
	fxqt_movie(&a);
	fxqt_call(&a, FXQT_I_DURATION);
	fxqt_keep(&a, 4);
	fxqt_movie(&a);
	fxqt_call(&a, FXQT_I_SCALE);
	fxqt_keep(&a, 5);
	/* LoadMovieIntoRam(movie, 0, duration, 0) */
	fxqt_movie(&a);
	fxqt_li(&a, 4, 0);
	fx_emit(&a, fx_d(FX_OP_LWZ, 5, 2, FXQT_OUT_AT + 16));
	fxqt_li(&a, 6, 0);
	fxqt_call(&a, FXQT_I_LOAD);
	fxqt_keep(&a, 6);
	fxqt_movie(&a);
	fxqt_call(&a, FXQT_I_GETACTIVE);
	fxqt_keep(&a, 7);
	fxqt_movie(&a);
	fxqt_li(&a, 4, 0x82);
	fxqt_call(&a, FXQT_I_SETVOLUME);
	fxqt_movie(&a);
	fxqt_call(&a, FXQT_I_GETVOLUME);
	fxqt_keep(&a, 8);
	fxqt_call(&a, FXQT_I_ERROR);
	fxqt_keep(&a, 9);
	fx_emit(&a, fx_d(FXQT_OP_LHA, 3, 2, FXQT_REFNUM_AT));
	fxqt_call(&a, FXQT_I_CLOSE);
	fxqt_keep(&a, 10);
	fxqt_movie(&a);
	fxqt_li(&a, 4, 0);
	fxqt_call(&a, FXQT_I_TIME);
	fxqt_keep(&a, 11);
	fxqt_movie(&a);
	fxqt_call(&a, FXQT_I_START);
	/* do MoviesTask(movie, 0) while !IsMovieDone(movie) */
	loop = a.n;
	fxqt_movie(&a);
	fxqt_li(&a, 4, 0);
	fxqt_call(&a, FXQT_I_TASK);
	fxqt_movie(&a);
	fxqt_call(&a, FXQT_I_DONE);
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXQT_OUT_AT + 4 * 13));
	fx_emit(&a, fx_d(FX_OP_CMPWI, 0, 3, 0));
	back = fx_emit(&a, 0x41820000u);                            /* beq loop */
	fx_branch_to(&a, back, loop, 0xFFFCu);
	fxqt_movie(&a);
	fxqt_li(&a, 4, 0);
	fxqt_call(&a, FXQT_I_TIME);
	fxqt_keep(&a, 12);
	fxqt_movie(&a);
	fxqt_li(&a, 4, 0);
	fxqt_call(&a, FXQT_I_SETACTIVE);
	fxqt_movie(&a);
	fxqt_call(&a, FXQT_I_GETACTIVE);
	fxqt_keep(&a, 14);
	fxqt_movie(&a);
	fxqt_call(&a, FXQT_I_DISPOSE);
	fxqt_call(&a, FXQT_I_ERROR);
	fxqt_keep(&a, 15);
	fxqt_call(&a, FXQT_I_EXIT);
	fxqt_li(&a, 3, 1);                                           /* write(1, out, 64) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXQT_OUT_AT));
	fxqt_li(&a, 5, FXQT_OUT_LEN);
	fxqt_call(&a, FXQT_I_WRITE);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXQT_OUT_LEN));          /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app_from(b, FXQT_MAX, "QuickTimeLib", a.w, a.n, FXQT_DATA_LEN, names, FXQT_IMPORTS, &data);
	if (len) {
		/* FSSpec: short vRefNum, long parID, Str63 name */
		data[FXQT_SPEC_AT + 6] = sizeof file - 1;
		memcpy(data + FXQT_SPEC_AT + 7, file, sizeof file - 1);
	}
	return len;
}

#endif
