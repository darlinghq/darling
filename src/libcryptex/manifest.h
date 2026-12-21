/* Copyright (C) 2026 Lubos Dolezel */

#ifndef DARLING_CRYPTEX_MANIFEST_H
#define DARLING_CRYPTEX_MANIFEST_H

#import "selection.h"

int cryptex_attach_personalized_manifest(CryptexImage *image, int descriptor);
int cryptex_fcopy_personalized_manifest(CryptexImage *image, int descriptor);

#endif
