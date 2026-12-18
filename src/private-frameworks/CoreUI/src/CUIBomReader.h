/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <Foundation/Foundation.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef struct CUIBomBlockPtr {
    uint32_t offset;
    uint32_t length;
} CUIBomBlockPtr;

typedef struct CUIBomReader {
    FILE *fp;
    uint64_t fileSize;
    CUIBomBlockPtr *blocks;
    uint32_t blockCount;
} CUIBomReader;

typedef void (*CUIBomTreeVisitorFn)(const CUIBomReader *r, uint32_t keyBlk, uint32_t valBlk, void *ctx);

#define CUI_HIDDEN __attribute__((visibility("hidden")))

CUI_HIDDEN uint16_t cui_read_be16(const uint8_t *p);
CUI_HIDDEN uint32_t cui_read_be32(const uint8_t *p);
CUI_HIDDEN uint16_t cui_read_le16(const uint8_t *p);
CUI_HIDDEN uint32_t cui_read_le32(const uint8_t *p);
CUI_HIDDEN double cui_read_le_double(const uint8_t *p);

CUI_HIDDEN BOOL cui_bom_open(const char *path, CUIBomReader *r, NSMutableDictionary *varsOut);
CUI_HIDDEN void cui_bom_close(CUIBomReader *r);
CUI_HIDDEN BOOL cui_bom_read_block(const CUIBomReader *r, uint32_t blockID, uint8_t **outBuf, size_t *outLen);
CUI_HIDDEN void cui_bom_walk_tree(const CUIBomReader *r, uint32_t treeBlk, CUIBomTreeVisitorFn visitor, void *ctx);
