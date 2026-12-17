// CFLAGS: -framework Foundation -framework CoreGraphics -fno-objc-arc
// Copyright (C) 2026 Darling Developers
// Clean-room unit test for CUICatalog / CUINamedColor BOM/CAR named color lookup.

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#include <dlfcn.h>
#include <math.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

@interface NSObject (CUINamedLookupTest)
- (instancetype)initWithURL:(NSURL *)url error:(NSError **)error;
- (NSArray *)appearanceNames;
- (id)colorWithName:(NSString *)name displayGamut:(NSInteger)gamut
        deviceIdiom:(NSInteger)idiom appearanceName:(NSString *)appearanceName;
- (id)imageWithName:(NSString *)name scaleFactor:(double)scaleFactor
       displayGamut:(NSInteger)gamut layoutDirection:(NSInteger)layoutDirection
     appearanceName:(NSString *)appearanceName locale:(NSLocale *)locale;
- (id)namedVectorGlyphWithName:(NSString *)name scaleFactor:(double)scaleFactor
                   deviceIdiom:(NSInteger)idiom layoutDirection:(NSInteger)layoutDirection
                     glyphSize:(NSInteger)glyphSize glyphWeight:(NSInteger)glyphWeight
                glyphPointSize:(double)glyphPointSize appearanceName:(NSString *)appearanceName
                        locale:(NSLocale *)locale;
- (CGColorRef)cgColor;
- (NSString *)name;
- (NSString *)systemColorName;
- (BOOL)substituteWithSystemColor;
@end

static int g_fail = 0;

static void test_check(BOOL ok, const char *msg)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", msg);
    if (!ok) g_fail = 1;
}

static void put_be16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);  p[3] = (uint8_t)v;
}
static void put_le16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;         p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static void put_le_double(uint8_t *p, double v) {
    uint64_t raw = 0;
    memcpy(&raw, &v, sizeof(raw));
    put_le32(p, (uint32_t)raw);
    put_le32(p + 4, (uint32_t)(raw >> 32));
}

typedef struct {
    NSMutableData *data;
    uint32_t blkOff[64];
    uint32_t blkLen[64];
    uint32_t nBlks;
} BomBuilder;

static uint32_t bom_add_block(BomBuilder *b, const void *bytes, uint32_t len)
{
    uint32_t idx = b->nBlks++;
    b->blkOff[idx] = (uint32_t)[b->data length];
    b->blkLen[idx] = len;
    if (len > 0) [b->data appendBytes:bytes length:len];
    return idx;
}

static uint32_t bom_add_str(BomBuilder *b, const char *s)
{
    return bom_add_block(b, s, (uint32_t)strlen(s));
}

static uint32_t bom_add_tree_leaf(BomBuilder *b, const uint32_t *keys, const uint32_t *vals,
                                  uint16_t count, uint32_t forward)
{
    uint8_t buf[256];
    put_be16(buf, 1);
    put_be16(buf + 2, count);
    put_be32(buf + 4, forward);
    put_be32(buf + 8, 0);
    for (uint16_t i = 0; i < count; i++) {
        put_be32(buf + 12 + i * 8, vals[i]);
        put_be32(buf + 16 + i * 8, keys[i]);
    }
    return bom_add_block(b, buf, 12 + count * 8);
}

static uint32_t bom_add_tree_hdr(BomBuilder *b, uint32_t rootBlk, uint32_t pathCount)
{
    uint8_t hdr[21];
    memcpy(hdr, "tree", 4);
    put_be32(hdr + 4, 1);
    put_be32(hdr + 8, rootBlk);
    put_be32(hdr + 12, 4096);
    put_be32(hdr + 16, pathCount);
    hdr[20] = 0;
    return bom_add_block(b, hdr, sizeof(hdr));
}

static uint32_t add_color_csi(BomBuilder *b, uint32_t csID, double r, double g, double bl, double a)
{
    uint8_t buf[184 + 48];
    memset(buf, 0, sizeof(buf));
    put_le32(buf, 0x43545349U);
    put_le32(buf + 4, 1);
    put_le32(buf + 28, csID);
    put_le16(buf + 36, 1009);
    put_le32(buf + 180, 48);
    uint8_t *c = buf + 184;
    put_le32(c, 0x434f4c52U);
    put_le32(c + 4, 0);
    put_le32(c + 8, csID);
    put_le32(c + 12, 4);
    put_le_double(c + 16, r);
    put_le_double(c + 24, g);
    put_le_double(c + 32, bl);
    put_le_double(c + 40, a);
    return bom_add_block(b, buf, sizeof(buf));
}

static BOOL write_cleanroom_car(const char *path)
{
    BomBuilder b;
    memset(&b, 0, sizeof(b));
    b.data = [NSMutableData dataWithLength:512];
    b.nBlks = 1;

    uint8_t kfmt[32];
    put_le32(kfmt, 0x6b666d74U);
    put_le32(kfmt + 4, 0);
    put_le32(kfmt + 8, 5);
    put_le32(kfmt + 12, 1);  /* Element */
    put_le32(kfmt + 16, 2);  /* Part */
    put_le32(kfmt + 20, 7);  /* Appearance */
    put_le32(kfmt + 24, 17); /* Identifier */
    put_le32(kfmt + 28, 24); /* DisplayGamut */
    uint32_t kfmtBlk = bom_add_block(&b, kfmt, sizeof(kfmt));

    uint8_t v0[2], v1[2];
    put_le16(v0, 0);
    put_le16(v1, 1);
    uint32_t akKeys[2] = { bom_add_str(&b, "NSAppearanceNameAqua"), bom_add_str(&b, "NSAppearanceNameDarkAqua") };
    uint32_t akVals[2] = { bom_add_block(&b, v0, 2), bom_add_block(&b, v1, 2) };
    uint32_t akTree = bom_add_tree_hdr(&b, bom_add_tree_leaf(&b, akKeys, akVals, 2, 0), 2);

    uint8_t f1[18], f2[18];
    put_le16(f1, 0); put_le16(f1 + 2, 0); put_le16(f1 + 4, 3);
    put_le16(f1 + 6, 1); put_le16(f1 + 8, 85); put_le16(f1 + 10, 2); put_le16(f1 + 12, 220); put_le16(f1 + 14, 17); put_le16(f1 + 16, 1);
    memcpy(f2, f1, sizeof(f1));
    put_le16(f2 + 16, 2);
    uint32_t fkKeys[2] = { bom_add_str(&b, "TestUniversal"), bom_add_str(&b, "TestAquaDark") };
    uint32_t fkVals[2] = { bom_add_block(&b, f1, sizeof(f1)), bom_add_block(&b, f2, sizeof(f2)) };
    uint32_t fkTree = bom_add_tree_hdr(&b, bom_add_tree_leaf(&b, fkKeys, fkVals, 2, 0), 2);

    uint8_t rk1[10], rk2[10], rk3[10];
    put_le16(rk1, 85); put_le16(rk1 + 2, 220); put_le16(rk1 + 4, 0); put_le16(rk1 + 6, 1); put_le16(rk1 + 8, 0);
    put_le16(rk2, 85); put_le16(rk2 + 2, 220); put_le16(rk2 + 4, 0); put_le16(rk2 + 6, 2); put_le16(rk2 + 8, 0);
    put_le16(rk3, 85); put_le16(rk3 + 2, 220); put_le16(rk3 + 4, 1); put_le16(rk3 + 6, 2); put_le16(rk3 + 8, 0);

    uint32_t leaf2Keys[1] = { bom_add_block(&b, rk3, sizeof(rk3)) };
    uint32_t leaf2Vals[1] = { add_color_csi(&b, 4, 0.3, 0.9, 0.2, 0.75) };
    uint32_t leaf2 = bom_add_tree_leaf(&b, leaf2Keys, leaf2Vals, 1, 0);

    uint32_t leaf1Keys[2] = { bom_add_block(&b, rk1, sizeof(rk1)), bom_add_block(&b, rk2, sizeof(rk2)) };
    uint32_t leaf1Vals[2] = { add_color_csi(&b, 1, 0.9, 0.4, 0.1, 1.0), add_color_csi(&b, 1, 0.1, 0.2, 0.8, 1.0) };
    uint32_t leaf1 = bom_add_tree_leaf(&b, leaf1Keys, leaf1Vals, 2, leaf2);

    uint8_t rootBuf[12 + 8];
    put_be16(rootBuf, 0); put_be16(rootBuf + 2, 1); put_be32(rootBuf + 4, 0); put_be32(rootBuf + 8, 0);
    put_be32(rootBuf + 12, leaf1); put_be32(rootBuf + 16, leaf1Keys[1]);
    uint32_t rendTree = bom_add_tree_hdr(&b, bom_add_block(&b, rootBuf, sizeof(rootBuf)), 3);

    uint32_t indexOff = (uint32_t)[b.data length];
    uint32_t indexLen = 4 + b.nBlks * 8;
    NSMutableData *idx = [NSMutableData dataWithLength:indexLen];
    uint8_t *ip = (uint8_t *)[idx mutableBytes];
    put_be32(ip, b.nBlks);
    for (uint32_t i = 0; i < b.nBlks; i++) {
        put_be32(ip + 4 + i * 8, b.blkOff[i]);
        put_be32(ip + 8 + i * 8, b.blkLen[i]);
    }
    [b.data appendData:idx];

    uint32_t varsOff = (uint32_t)[b.data length];
    const char *vnames[4] = { "KEYFORMAT", "APPEARANCEKEYS", "FACETKEYS", "RENDITIONS" };
    uint32_t vblks[4] = { kfmtBlk, akTree, fkTree, rendTree };
    uint8_t vbuf[128];
    put_be32(vbuf, 4);
    uint32_t vp = 4;
    for (int i = 0; i < 4; i++) {
        uint8_t nl = (uint8_t)strlen(vnames[i]);
        put_be32(vbuf + vp, vblks[i]);
        vbuf[vp + 4] = nl;
        memcpy(vbuf + vp + 5, vnames[i], nl);
        vp += 5 + nl;
    }
    [b.data appendBytes:vbuf length:vp];

    uint8_t *hdr = (uint8_t *)[b.data mutableBytes];
    memcpy(hdr, "BOMStore", 8);
    put_be32(hdr + 8, 1);
    put_be32(hdr + 12, b.nBlks - 1);
    put_be32(hdr + 16, indexOff);
    put_be32(hdr + 20, indexLen);
    put_be32(hdr + 24, varsOff);
    put_be32(hdr + 28, vp);

    return [b.data writeToFile:[NSString stringWithUTF8String:path] atomically:YES];
}

static BOOL color_matches(id nc, const char *expName, double r, double g, double bl, double a)
{
    if (nc == nil) return NO;
    if (![[nc name] isEqualToString:[NSString stringWithUTF8String:expName]]) return NO;
    if ([nc systemColorName] != nil || [nc substituteWithSystemColor] != NO) return NO;
    CGColorRef cg = [nc cgColor];
    if (cg == NULL || CGColorGetNumberOfComponents(cg) != 4) return NO;
    const CGFloat *c = CGColorGetComponents(cg);
    return fabs(c[0] - r) < 1e-4 && fabs(c[1] - g) < 1e-4 && fabs(c[2] - bl) < 1e-4 && fabs(c[3] - a) < 1e-4;
}

int main(void)
{
    char carPath[] = "/tmp/coreui_named_lookup_XXXXXX.car";
    char badPath[] = "/tmp/coreui_named_bad_XXXXXX.car";
    int fd1 = mkstemps(carPath, 4);
    int fd2 = mkstemps(badPath, 4);
    if (fd1 < 0 || fd2 < 0) return 1;
    close(fd1);
    close(fd2);

    @autoreleasepool {
        void *h = dlopen("/System/Library/PrivateFrameworks/CoreUI.framework/CoreUI", RTLD_NOW);
        test_check(h != NULL, "CoreUI loads");
        Class catCls = objc_getClass("CUICatalog");
        Class colCls = objc_getClass("CUINamedColor");
        test_check(catCls != Nil && colCls != Nil, "CUICatalog and CUINamedColor classes exist");
        test_check([colCls instancesRespondToSelector:@selector(cgColor)] &&
              [colCls instancesRespondToSelector:@selector(name)] &&
              [colCls instancesRespondToSelector:@selector(systemColorName)] &&
              [colCls instancesRespondToSelector:@selector(substituteWithSystemColor)],
              "CUINamedColor exposes expected selectors");

        test_check(write_cleanroom_car(carPath), "synthesized clean-room .car fixture");

        int pipefd[2] = { -1, -1 };
        int savedErr = dup(STDERR_FILENO);
        BOOL capturedErr = (savedErr >= 0 && pipe(pipefd) == 0);
        if (capturedErr) dup2(pipefd[1], STDERR_FILENO);

        NSError *err = nil;
        id cat = [[catCls alloc] initWithURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:carPath]] error:&err];
        test_check(cat != nil && err == nil, "CUICatalog initWithURL succeeds on clean-room .car");

        NSArray *expectedApps = [NSArray arrayWithObjects:@"NSAppearanceNameAqua", @"NSAppearanceNameDarkAqua", nil];
        test_check([[cat appearanceNames] isEqualToArray:expectedApps], "appearanceNames extracted from APPEARANCEKEYS");

        for (NSInteger gamut = 0; gamut <= 1; gamut++) {
            id uAqua = [cat colorWithName:@"TestUniversal" displayGamut:gamut deviceIdiom:0 appearanceName:@"NSAppearanceNameAqua"];
            id uNil  = [cat colorWithName:@"TestUniversal" displayGamut:gamut deviceIdiom:0 appearanceName:nil];
            id uDark = [cat colorWithName:@"TestUniversal" displayGamut:gamut deviceIdiom:0 appearanceName:@"NSAppearanceNameDarkAqua"];
            test_check(color_matches(uAqua, "TestUniversal", 0.9, 0.4, 0.1, 1.0), "TestUniversal Aqua matches");
            test_check(color_matches(uNil,  "TestUniversal", 0.9, 0.4, 0.1, 1.0), "TestUniversal nil defaults to Aqua");
            test_check(uDark == nil, "TestUniversal DarkAqua returns nil");

            id adAqua = [cat colorWithName:@"TestAquaDark" displayGamut:gamut deviceIdiom:0 appearanceName:@"NSAppearanceNameAqua"];
            id adNil  = [cat colorWithName:@"TestAquaDark" displayGamut:gamut deviceIdiom:0 appearanceName:nil];
            id adDark = [cat colorWithName:@"TestAquaDark" displayGamut:gamut deviceIdiom:0 appearanceName:@"NSAppearanceNameDarkAqua"];
            test_check(color_matches(adAqua, "TestAquaDark", 0.1, 0.2, 0.8, 1.0), "TestAquaDark Aqua matches");
            test_check(color_matches(adNil,  "TestAquaDark", 0.1, 0.2, 0.8, 1.0), "TestAquaDark nil matches Aqua");
            test_check(color_matches(adDark, "TestAquaDark", 0.3, 0.9, 0.2, 0.75), "TestAquaDark DarkAqua matches");

            test_check([cat colorWithName:@"__nonexistent_x57__" displayGamut:gamut deviceIdiom:0 appearanceName:@"NSAppearanceNameAqua"] == nil,
                  "nonexistent color returns nil");
        }
        test_check([cat colorWithName:nil displayGamut:0 deviceIdiom:0 appearanceName:nil] == nil, "nil color name returns nil");
        test_check([cat colorWithName:@"" displayGamut:0 deviceIdiom:0 appearanceName:nil] == nil, "empty color name returns nil");
        test_check([cat imageWithName:@"star" scaleFactor:2.0 displayGamut:0 layoutDirection:0 appearanceName:@"NSAppearanceNameAqua" locale:nil] == nil,
              "imageWithName returns nil");
        test_check([cat namedVectorGlyphWithName:@"star" scaleFactor:2.0 deviceIdiom:0 layoutDirection:0 glyphSize:0 glyphWeight:0 glyphPointSize:16.0 appearanceName:@"NSAppearanceNameAqua" locale:nil] == nil,
              "namedVectorGlyphWithName returns nil");
        [cat release];

        uint8_t badBytes[600];
        memset(badBytes, 0xFF, sizeof(badBytes));
        memcpy(badBytes, "BOMStore", 8);
        [[NSData dataWithBytes:badBytes length:sizeof(badBytes)] writeToFile:[NSString stringWithUTF8String:badPath] atomically:YES];
        id badCat = [[catCls alloc] initWithURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:badPath]] error:NULL];
        test_check(badCat != nil && [[badCat appearanceNames] count] == 0 &&
              [badCat colorWithName:@"TestUniversal" displayGamut:0 deviceIdiom:0 appearanceName:nil] == nil,
              "malformed .car safely yields empty appearances and nil color");
        [badCat release];

        if (capturedErr) {
            fflush(stderr);
            dup2(savedErr, STDERR_FILENO);
            close(savedErr);
            close(pipefd[1]);
            char errBuf[4096];
            ssize_t n = read(pipefd[0], errBuf, sizeof(errBuf) - 1);
            close(pipefd[0]);
            errBuf[(n > 0) ? n : 0] = '\0';
            test_check(strstr(errBuf, "Stub called:") == NULL, "zero Stub called messages on stderr");
        } else if (savedErr >= 0) {
            close(savedErr);
        }
    }

    unlink(carPath);
    unlink(badPath);
    return g_fail;
}
