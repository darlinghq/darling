/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The check of classic_qd_native.h's offsets and sizes against Darling's own QD.h: it compiles only if QD.h's BitMap, PixMap and GDevice are laid out as the
   header says for the host's pointer size (nothing in it runs). The same file is compiled twice: for the 32-bit PowerPC of LaunchCFMApp (like
   classic_nav_check) and for a 64-bit host, with test_classic_qd_native, which has stubs of the Mac types. */
#include <stddef.h>

#include <QD/QD.h>

#include "classic_qd_native.h"

_Static_assert(sizeof(struct BitMap) == CQN_BITMAP_SIZE, "BitMap is not the size classic_qd_native.h says");
_Static_assert(offsetof(struct BitMap, rowBytes) == CQN_ROWBYTES, "BitMap.rowBytes");
_Static_assert(offsetof(struct BitMap, bounds) == CQN_ROWBYTES + 2, "BitMap.bounds");
_Static_assert(offsetof(struct PixMap, rowBytes) == CQN_ROWBYTES, "PixMap.rowBytes");
_Static_assert(offsetof(struct PixMap, bounds) == CQN_ROWBYTES + 2, "PixMap.bounds");
_Static_assert(offsetof(struct PixMap, pmVersion) == CQN_PTR + 10, "PixMap.pmVersion");
_Static_assert(offsetof(struct PixMap, packType) == CQN_PTR + 12, "PixMap.packType");
_Static_assert(offsetof(struct PixMap, packSize) == CQN_PTR + 14, "PixMap.packSize");
_Static_assert(offsetof(struct PixMap, hRes) == CQN_PTR + 18, "PixMap.hRes");
_Static_assert(offsetof(struct PixMap, vRes) == CQN_PTR + 22, "PixMap.vRes");
_Static_assert(offsetof(struct PixMap, pixelType) == CQN_PTR + 26, "PixMap.pixelType");
_Static_assert(offsetof(struct PixMap, pixelSize) == CQN_PTR + 28, "PixMap.pixelSize");
_Static_assert(offsetof(struct PixMap, cmpCount) == CQN_PTR + 30, "PixMap.cmpCount");
_Static_assert(offsetof(struct PixMap, cmpSize) == CQN_PTR + 32, "PixMap.cmpSize");
_Static_assert(offsetof(struct PixMap, pixelFormat) == CQN_PTR + 34, "PixMap.pixelFormat");
_Static_assert(offsetof(struct PixMap, pmTable) == CQN_PTR + 38, "PixMap.pmTable");
_Static_assert(offsetof(struct PixMap, pmExt) == CQN_PTR + 38 + CQN_PTR, "PixMap.pmExt");
_Static_assert(sizeof(struct PixMap) == CQN_PTR + 38 + 2 * CQN_PTR, "PixMap is not the size classic_qd_native.h says");
_Static_assert(offsetof(struct GDevice, gdPMap) == CQN_GD_PMAP, "GDevice.gdPMap");
_Static_assert(offsetof(struct GDevice, gdRect) == CQN_GD_RECT, "GDevice.gdRect");

#ifdef CLASSIC_QD_CHECK_MAIN
int main(void) { return 0; }
#endif
