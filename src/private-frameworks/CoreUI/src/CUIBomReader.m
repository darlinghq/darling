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

#import "CUIBomReader.h"
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum {
    CUIBomMaxBlockBytes = 16U * 1024U * 1024U,
    CUIBomMaxBlockCount = 1000000U,
    CUIBomMaxTreeDepth = 32U
};

uint16_t cui_read_be16(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

uint32_t cui_read_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

uint16_t cui_read_le16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

uint32_t cui_read_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

double cui_read_le_double(const uint8_t *p)
{
    uint64_t raw = (uint64_t)cui_read_le32(p) | ((uint64_t)cui_read_le32(p + 4) << 32);
    double val = 0.0;
    memcpy(&val, &raw, sizeof(val));
    return val;
}

static BOOL bom_read_exact(FILE *fp, uint64_t offset, void *dst, size_t len)
{
    if (len == 0)
        return YES;
    if (fseeko(fp, (off_t)offset, SEEK_SET) != 0)
        return NO;
    return fread(dst, 1, len, fp) == len;
}

BOOL cui_bom_read_block(const CUIBomReader *r, uint32_t blockID, uint8_t **outBuf, size_t *outLen)
{
    if (blockID == 0 || blockID >= r->blockCount)
        return NO;
    CUIBomBlockPtr ptr = r->blocks[blockID];
    if (ptr.length == 0 || ptr.length > CUIBomMaxBlockBytes)
        return NO;
    if ((uint64_t)ptr.offset > r->fileSize || (uint64_t)ptr.length > r->fileSize - (uint64_t)ptr.offset)
        return NO;
    uint8_t *buf = (uint8_t *)malloc(ptr.length);
    if (buf == NULL)
        return NO;
    if (!bom_read_exact(r->fp, ptr.offset, buf, ptr.length)) {
        free(buf);
        return NO;
    }
    *outBuf = buf;
    *outLen = ptr.length;
    return YES;
}

void cui_bom_close(CUIBomReader *r)
{
    if (r->fp != NULL) {
        fclose(r->fp);
        r->fp = NULL;
    }
    free(r->blocks);
    r->blocks = NULL;
    r->blockCount = 0;
}

BOOL cui_bom_open(const char *path, CUIBomReader *r, NSMutableDictionary *varsOut)
{
    memset(r, 0, sizeof(*r));
    if (path == NULL || path[0] == '\0')
        return NO;
    FILE *fp = fopen(path, "rb");
    if (fp == NULL)
        return NO;
    struct stat st;
    if (fstat(fileno(fp), &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 512) {
        fclose(fp);
        return NO;
    }
    r->fp = fp;
    r->fileSize = (uint64_t)st.st_size;

    uint8_t hdr[512];
    if (!bom_read_exact(fp, 0, hdr, sizeof(hdr)) || memcmp(hdr, "BOMStore", 8) != 0) {
        cui_bom_close(r);
        return NO;
    }
    uint32_t version = cui_read_be32(hdr + 8);
    uint32_t indexOffset = cui_read_be32(hdr + 16);
    uint32_t indexLength = cui_read_be32(hdr + 20);
    uint32_t varsOffset = cui_read_be32(hdr + 24);
    uint32_t varsLength = cui_read_be32(hdr + 28);
    if (version == 0 || indexLength < 4 || indexLength > CUIBomMaxBlockBytes ||
        varsLength < 4 || varsLength > CUIBomMaxBlockBytes ||
        (uint64_t)indexOffset > r->fileSize || (uint64_t)indexLength > r->fileSize - indexOffset ||
        (uint64_t)varsOffset > r->fileSize || (uint64_t)varsLength > r->fileSize - varsOffset) {
        cui_bom_close(r);
        return NO;
    }

    uint8_t *idxBuf = (uint8_t *)malloc(indexLength);
    if (idxBuf == NULL || !bom_read_exact(fp, indexOffset, idxBuf, indexLength)) {
        free(idxBuf);
        cui_bom_close(r);
        return NO;
    }
    uint32_t ptrCount = cui_read_be32(idxBuf);
    if (ptrCount == 0 || ptrCount > CUIBomMaxBlockCount || (uint64_t)ptrCount * 8ULL > indexLength - 4ULL) {
        free(idxBuf);
        cui_bom_close(r);
        return NO;
    }
    r->blocks = (CUIBomBlockPtr *)calloc(ptrCount, sizeof(CUIBomBlockPtr));
    if (r->blocks == NULL) {
        free(idxBuf);
        cui_bom_close(r);
        return NO;
    }
    r->blockCount = ptrCount;
    for (uint32_t i = 0; i < ptrCount; i++) {
        const uint8_t *e = idxBuf + 4 + (size_t)i * 8;
        r->blocks[i].offset = cui_read_be32(e);
        r->blocks[i].length = cui_read_be32(e + 4);
    }
    free(idxBuf);

    if (varsOut != nil) {
        uint8_t *varsBuf = (uint8_t *)malloc(varsLength);
        if (varsBuf == NULL || !bom_read_exact(fp, varsOffset, varsBuf, varsLength)) {
            free(varsBuf);
            cui_bom_close(r);
            return NO;
        }
        uint32_t count = cui_read_be32(varsBuf);
        size_t pos = 4;
        for (uint32_t i = 0; i < count && pos + 5 <= varsLength; i++) {
            uint32_t blk = cui_read_be32(varsBuf + pos);
            uint8_t nlen = varsBuf[pos + 4];
            pos += 5;
            if (pos + nlen > varsLength)
                break;
            NSString *name = [[NSString alloc] initWithBytes:varsBuf + pos length:nlen encoding:NSUTF8StringEncoding];
            if (name != nil) {
                [varsOut setObject:[NSNumber numberWithUnsignedInt:blk] forKey:name];
                [name release];
            }
            pos += nlen;
        }
        free(varsBuf);
    }
    return YES;
}

static void bom_visit_node(const CUIBomReader *r, uint32_t nodeBlk, uint8_t *visited,
                           unsigned depth, CUIBomTreeVisitorFn visitor, void *ctx)
{
    while (nodeBlk != 0 && nodeBlk < r->blockCount && depth < CUIBomMaxTreeDepth) {
        if (visited[nodeBlk])
            return;
        visited[nodeBlk] = 1;

        uint8_t *buf = NULL;
        size_t len = 0;
        if (!cui_bom_read_block(r, nodeBlk, &buf, &len) || len < 12) {
            free(buf);
            return;
        }
        uint16_t isLeaf = cui_read_be16(buf);
        uint16_t count = cui_read_be16(buf + 2);
        uint32_t forward = cui_read_be32(buf + 4);
        if ((uint64_t)count * 8ULL > len - 12ULL) {
            free(buf);
            return;
        }
        if (isLeaf != 0) {
            for (uint16_t i = 0; i < count; i++) {
                const uint8_t *ent = buf + 12 + (size_t)i * 8;
                visitor(r, cui_read_be32(ent + 4), cui_read_be32(ent), ctx);
            }
            free(buf);
            nodeBlk = forward;
            continue;
        }
        for (uint16_t i = 0; i < count; i++) {
            const uint8_t *ent = buf + 12 + (size_t)i * 8;
            bom_visit_node(r, cui_read_be32(ent), visited, depth + 1, visitor, ctx);
        }
        free(buf);
        nodeBlk = forward;
    }
}

void cui_bom_walk_tree(const CUIBomReader *r, uint32_t treeBlk, CUIBomTreeVisitorFn visitor, void *ctx)
{
    uint8_t *tbuf = NULL;
    size_t tlen = 0;
    if (!cui_bom_read_block(r, treeBlk, &tbuf, &tlen))
        return;
    if (tlen < 21 || memcmp(tbuf, "tree", 4) != 0 || cui_read_be32(tbuf + 4) != 1) {
        free(tbuf);
        return;
    }
    uint32_t rootBlk = cui_read_be32(tbuf + 8);
    free(tbuf);

    uint8_t *visited = (uint8_t *)calloc(r->blockCount, 1);
    if (visited == NULL)
        return;
    bom_visit_node(r, rootBlk, visited, 0, visitor, ctx);
    free(visited);
}
