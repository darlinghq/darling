/* Copyright (C) 2026 Lubos Dolezel */

#ifndef DARLING_CRYPTEX_OPERATIONS_H
#define DARLING_CRYPTEX_OPERATIONS_H

#import "selection.h"

@class NSError;

int cryptex_mount(CryptexImage * __attribute__((ns_consumed)) image,
    CryptexAttributes *attributes, const char **mountPoint, NSError **error);
int cryptex_unmount(CryptexImage * __attribute__((ns_consumed)) image,
    CryptexAttributes *attributes, NSError **error);
int cryptex_personalize2(CryptexImage *image, CryptexAttributes *attributes, ...);

#endif
