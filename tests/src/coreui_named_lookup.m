// CFLAGS: -framework Foundation -framework CoreGraphics -fno-objc-arc
// Copyright (C) 2026 Darling Developers
// Clean-room unit test for CUICatalog / CUINamedColor BOM/CAR named color lookup.

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#include <dlfcn.h>
#include <errno.h>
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
- (NSString *)appearance;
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
    uint32_t blkOff[128];
    uint32_t blkLen[128];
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
    uint8_t buf[512];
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

static uint32_t add_color_csi_ncomp(BomBuilder *b, uint32_t csID, uint32_t ncomp,
                                    double r, double g, double bl, double a)
{
    uint8_t buf[184 + 16 + 9 * 8];
    uint32_t colrLen = 16 + ncomp * 8;
    memset(buf, 0, sizeof(buf));
    put_le32(buf, 0x43545349U);
    put_le32(buf + 4, 1);
    put_le32(buf + 28, csID);
    put_le16(buf + 36, 1009);
    put_le32(buf + 180, colrLen);
    uint8_t *c = buf + 184;
    put_le32(c, 0x434f4c52U);
    put_le32(c + 4, 0);
    put_le32(c + 8, csID);
    put_le32(c + 12, ncomp);
    double vals[9] = { r, g, bl, a, 0.0, 0.0, 0.0, 0.0, 0.0 };
    for (uint32_t i = 0; i < ncomp && i < 9; i++)
        put_le_double(c + 16 + i * 8, vals[i]);
    return bom_add_block(b, buf, 184 + colrLen);
}

static uint32_t add_facet(BomBuilder *b, uint16_t ident)
{
    uint8_t f[18];
    put_le16(f, 0); put_le16(f + 2, 0); put_le16(f + 4, 3);
    put_le16(f + 6, 1); put_le16(f + 8, 85);
    put_le16(f + 10, 2); put_le16(f + 12, 220);
    put_le16(f + 14, 17); put_le16(f + 16, ident);
    return bom_add_block(b, f, sizeof(f));
}

static uint32_t add_rkey(BomBuilder *b, uint16_t app, uint16_t ident, uint16_t gamut)
{
    uint8_t rk[10];
    put_le16(rk, 85); put_le16(rk + 2, 220);
    put_le16(rk + 4, app); put_le16(rk + 6, ident); put_le16(rk + 8, gamut);
    return bom_add_block(b, rk, sizeof(rk));
}

static BOOL bom_finish_and_write(BomBuilder *b, const char *vnames[], const uint32_t vblks[],
                                 uint32_t nvars, const char *path)
{
    uint32_t indexOff = (uint32_t)[b->data length];
    uint32_t indexLen = 4 + b->nBlks * 8;
    NSMutableData *idx = [NSMutableData dataWithLength:indexLen];
    uint8_t *ip = (uint8_t *)[idx mutableBytes];
    put_be32(ip, b->nBlks);
    for (uint32_t i = 0; i < b->nBlks; i++) {
        put_be32(ip + 4 + i * 8, b->blkOff[i]);
        put_be32(ip + 8 + i * 8, b->blkLen[i]);
    }
    [b->data appendData:idx];

    uint32_t varsOff = (uint32_t)[b->data length];
    uint8_t vbuf[256];
    put_be32(vbuf, nvars);
    uint32_t vp = 4;
    for (uint32_t i = 0; i < nvars; i++) {
        uint8_t nl = (uint8_t)strlen(vnames[i]);
        put_be32(vbuf + vp, vblks[i]);
        vbuf[vp + 4] = nl;
        memcpy(vbuf + vp + 5, vnames[i], nl);
        vp += 5 + nl;
    }
    [b->data appendBytes:vbuf length:vp];

    uint8_t *hdr = (uint8_t *)[b->data mutableBytes];
    memcpy(hdr, "BOMStore", 8);
    put_be32(hdr + 8, 1);
    put_be32(hdr + 12, b->nBlks - 1);
    put_be32(hdr + 16, indexOff);
    put_be32(hdr + 20, indexLen);
    put_be32(hdr + 24, varsOff);
    put_be32(hdr + 28, vp);
    return [b->data writeToFile:[NSString stringWithUTF8String:path] atomically:YES];
}

static BOOL write_cleanroom_car(const char *path, BOOL lightOnly)
{
    BomBuilder b;
    memset(&b, 0, sizeof(b));
    b.data = [NSMutableData dataWithLength:512];
    b.nBlks = 1;

    uint8_t kfmt[32];
    put_le32(kfmt, 0x6b666d74U);
    put_le32(kfmt + 4, 0);
    put_le32(kfmt + 8, 5);
    put_le32(kfmt + 12, 1); put_le32(kfmt + 16, 2); put_le32(kfmt + 20, 7);
    put_le32(kfmt + 24, 17); put_le32(kfmt + 28, 24);
    uint32_t kfmtBlk = bom_add_block(&b, kfmt, sizeof(kfmt));

    uint8_t v0[2], v1[2];
    put_le16(v0, 0); put_le16(v1, 1);
    uint32_t akKeys[2] = { bom_add_str(&b, "NSAppearanceNameAqua"), bom_add_str(&b, "NSAppearanceNameDarkAqua") };
    uint32_t akVals[2] = { bom_add_block(&b, v0, 2), bom_add_block(&b, v1, 2) };
    uint32_t akN = lightOnly ? 1 : 2;
    uint32_t akTree = bom_add_tree_hdr(&b, bom_add_tree_leaf(&b, akKeys, akVals, akN, 0), akN);

    const char *fnames[7] = {
        "TestUniversal", "TestAquaDark", "TestGamutAll",
        "TestGamutUnivSrgb", "TestGamutSrgbOnly", "TestBadNcomp0", "TestBadNcomp9"
    };
    uint32_t fkKeys[7], fkVals[7];
    for (uint16_t i = 0; i < 7; i++) {
        fkKeys[i] = bom_add_str(&b, fnames[i]);
        fkVals[i] = add_facet(&b, (uint16_t)(i + 1));
    }
    uint32_t fkTree = bom_add_tree_hdr(&b, bom_add_tree_leaf(&b, fkKeys, fkVals, 7, 0), 7);

    uint32_t l2Keys[9] = {
        add_rkey(&b, 1, 2, 0), add_rkey(&b, 0, 3, 0), add_rkey(&b, 0, 3, 1),
        add_rkey(&b, 0, 3, 2), add_rkey(&b, 0, 4, 0), add_rkey(&b, 0, 4, 1),
        add_rkey(&b, 0, 5, 1), add_rkey(&b, 0, 6, 0), add_rkey(&b, 0, 7, 0),
    };
    uint32_t l2Vals[9] = {
        add_color_csi_ncomp(&b, 4, 4, 0.3, 0.9, 0.2, 0.75),
        add_color_csi_ncomp(&b, 1, 4, 0.2, 0.2, 0.2, 1.0),
        add_color_csi_ncomp(&b, 1, 4, 0.4, 0.4, 0.4, 1.0),
        add_color_csi_ncomp(&b, 3, 4, 0.6, 0.6, 0.6, 1.0),
        add_color_csi_ncomp(&b, 1, 4, 0.25, 0.25, 0.25, 1.0),
        add_color_csi_ncomp(&b, 1, 4, 0.45, 0.45, 0.45, 1.0),
        add_color_csi_ncomp(&b, 1, 4, 0.55, 0.55, 0.55, 1.0),
        add_color_csi_ncomp(&b, 1, 0, 0.0, 0.0, 0.0, 1.0),
        add_color_csi_ncomp(&b, 1, 9, 0.0, 0.0, 0.0, 1.0),
    };
    uint32_t leaf2 = bom_add_tree_leaf(&b, l2Keys, l2Vals, 9, 0);

    uint32_t l1Keys[2] = { add_rkey(&b, 0, 1, 0), add_rkey(&b, 0, 2, 0) };
    uint32_t l1Vals[2] = {
        add_color_csi_ncomp(&b, 1, 4, 0.9, 0.4, 0.1, 1.0),
        add_color_csi_ncomp(&b, 1, 4, 0.1, 0.2, 0.8, 1.0),
    };
    uint32_t leaf1 = bom_add_tree_leaf(&b, l1Keys, l1Vals, 2, leaf2);

    uint8_t rootBuf[20];
    put_be16(rootBuf, 0); put_be16(rootBuf + 2, 1); put_be32(rootBuf + 4, 0); put_be32(rootBuf + 8, 0);
    put_be32(rootBuf + 12, leaf1); put_be32(rootBuf + 16, l1Keys[1]);
    uint32_t rendTree = bom_add_tree_hdr(&b, bom_add_block(&b, rootBuf, sizeof(rootBuf)), 11);

    const char *vnames[4] = { "KEYFORMAT", "APPEARANCEKEYS", "FACETKEYS", "RENDITIONS" };
    uint32_t vblks[4] = { kfmtBlk, akTree, fkTree, rendTree };
    return bom_finish_and_write(&b, vnames, vblks, 4, path);
}

static BOOL write_cyclic_car(const char *path)
{
    BomBuilder b;
    memset(&b, 0, sizeof(b));
    b.data = [NSMutableData dataWithLength:512];
    b.nBlks = 1;

    uint8_t node[20];
    put_be16(node, 0); put_be16(node + 2, 1);
    put_be32(node + 4, 1); /* forward self-cycle to block 1 */
    put_be32(node + 8, 0);
    put_be32(node + 12, 1); /* child self-cycle to block 1 */
    put_be32(node + 16, 0);
    uint32_t nodeBlk = bom_add_block(&b, node, sizeof(node));
    uint32_t treeBlk = bom_add_tree_hdr(&b, nodeBlk, 1);

    const char *vnames[1] = { "APPEARANCEKEYS" };
    uint32_t vblks[1] = { treeBlk };
    return bom_finish_and_write(&b, vnames, vblks, 1, path);
}

static BOOL color_matches(id nc, const char *expName, double r, double g, double bl, double a)
{
    if (nc == nil || ![[nc name] isEqualToString:[NSString stringWithUTF8String:expName]]) return NO;
    if ([nc systemColorName] != nil || [nc substituteWithSystemColor] != NO) return NO;
    CGColorRef cg = [nc cgColor];
    if (cg == NULL || CGColorGetNumberOfComponents(cg) != 4) return NO;
    const CGFloat *c = CGColorGetComponents(cg);
    return fabs(c[0] - r) < 1e-4 && fabs(c[1] - g) < 1e-4 && fabs(c[2] - bl) < 1e-4 && fabs(c[3] - a) < 1e-4;
}

static BOOL make_temp_car(char *tmpl)
{
    int fd = mkstemps(tmpl, 4);
    if (fd < 0) return NO;
    close(fd);
    return YES;
}

int main(void)
{
    char carPath[] = "/tmp/coreui_named_lookup_XXXXXX.car";
    char badPath[] = "/tmp/coreui_named_bad_XXXXXX.car";
    char cycPath[] = "/tmp/coreui_named_cyc_XXXXXX.car";
    char lightPath[] = "/tmp/coreui_named_light_XXXXXX.car";
    if (!make_temp_car(carPath)) return 1;
    if (!make_temp_car(badPath)) { unlink(carPath); return 1; }
    if (!make_temp_car(cycPath)) { unlink(carPath); unlink(badPath); return 1; }
    if (!make_temp_car(lightPath)) { unlink(carPath); unlink(badPath); unlink(cycPath); return 1; }

    int pipefd[2] = { -1, -1 };
    int savedErr = dup(STDERR_FILENO);
    BOOL capturedErr = (savedErr >= 0 && pipe(pipefd) == 0);
    if (capturedErr) dup2(pipefd[1], STDERR_FILENO);

    @autoreleasepool {
        void *h = dlopen("/System/Library/PrivateFrameworks/CoreUI.framework/CoreUI", RTLD_NOW);
        test_check(h != NULL, "CoreUI loads");
        Class catCls = objc_getClass("CUICatalog");
        Class colCls = objc_getClass("CUINamedColor");
        test_check(catCls != Nil && colCls != Nil, "CUICatalog and CUINamedColor classes exist");
        test_check([colCls instancesRespondToSelector:@selector(cgColor)] &&
              [colCls instancesRespondToSelector:@selector(name)] &&
              [colCls instancesRespondToSelector:@selector(systemColorName)] &&
              [colCls instancesRespondToSelector:@selector(substituteWithSystemColor)] &&
              [colCls instancesRespondToSelector:@selector(appearance)],
              "CUINamedColor exposes expected selectors");
        test_check(write_cleanroom_car(carPath, NO), "synthesized clean-room .car fixture");

        NSError *err = nil;
        id cat = [[catCls alloc] initWithURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:carPath]] error:&err];
        test_check(cat != nil && err == nil, "CUICatalog initWithURL succeeds on clean-room .car");
        NSArray *expectedApps = [NSArray arrayWithObjects:@"NSAppearanceNameAqua", @"NSAppearanceNameDarkAqua", nil];
        test_check([[cat appearanceNames] isEqualToArray:expectedApps], "appearanceNames extracted from APPEARANCEKEYS");

        for (NSInteger gamut = 0; gamut <= 1; gamut++) {
            test_check(color_matches([cat colorWithName:@"TestUniversal" displayGamut:gamut deviceIdiom:0 appearanceName:@"NSAppearanceNameAqua"], "TestUniversal", 0.9, 0.4, 0.1, 1.0), "TestUniversal Aqua matches");
            test_check(color_matches([cat colorWithName:@"TestUniversal" displayGamut:gamut deviceIdiom:0 appearanceName:nil], "TestUniversal", 0.9, 0.4, 0.1, 1.0), "TestUniversal nil defaults to Aqua");
            test_check(color_matches([cat colorWithName:@"TestUniversal" displayGamut:gamut deviceIdiom:0 appearanceName:@"NSAppearanceNameDarkAqua"], "TestUniversal", 0.9, 0.4, 0.1, 1.0), "TestUniversal DarkAqua falls back to the appearance-0 rendition");
            test_check(color_matches([cat colorWithName:@"TestAquaDark" displayGamut:gamut deviceIdiom:0 appearanceName:@"NSAppearanceNameAqua"], "TestAquaDark", 0.1, 0.2, 0.8, 1.0), "TestAquaDark Aqua matches");
            test_check(color_matches([cat colorWithName:@"TestAquaDark" displayGamut:gamut deviceIdiom:0 appearanceName:nil], "TestAquaDark", 0.1, 0.2, 0.8, 1.0), "TestAquaDark nil matches Aqua");
            test_check(color_matches([cat colorWithName:@"TestAquaDark" displayGamut:gamut deviceIdiom:0 appearanceName:@"NSAppearanceNameDarkAqua"], "TestAquaDark", 0.3, 0.9, 0.2, 0.75), "TestAquaDark DarkAqua matches");
            test_check([cat colorWithName:@"__nonexistent_x57__" displayGamut:gamut deviceIdiom:0 appearanceName:@"NSAppearanceNameAqua"] == nil, "nonexistent color returns nil");
        }
        {
            NSString *sys = @"NSAppearanceNameSystem", *dark = @"NSAppearanceNameDarkAqua";
            NSString *reqs[] = { @"NSAppearanceNameAqua", @"NSAppearanceNameDarkAqua", @"UIAppearanceAny", @"UIAppearanceDark", @"" };
            NSString *want[] = { sys, dark, sys, sys, sys };
            for (int i = 0; i < 5; i++) {
                id c = [cat colorWithName:@"TestAquaDark" displayGamut:0 deviceIdiom:0 appearanceName:reqs[i]];
                NSString *got = [c appearance];
                printf("appearance-case: requested='%s' expected='%s' actual='%s'\n", [reqs[i] UTF8String],
                       [want[i] UTF8String], c == nil ? "<nil color>" : got ? [got UTF8String] : "<nil>");
                test_check(c != nil && [got isKindOfClass:[NSString class]] && [got isEqualToString:want[i]],
                           "CUINamedColor appearance matches requested appearance name");
                if (i == 1) {
                    test_check(color_matches(c, "TestAquaDark", 0.3, 0.9, 0.2, 0.75), "DarkAqua request returns the dark color");
                } else {
                    test_check(color_matches(c, "TestAquaDark", 0.1, 0.2, 0.8, 1.0), "non-dark request returns the light color");
                }
            }
            id nilApp = [cat colorWithName:@"TestAquaDark" displayGamut:0 deviceIdiom:0 appearanceName:nil];
            test_check([[nilApp appearance] isEqualToString:sys], "CUINamedColor appearance is System for nil appearance name");
        }
        test_check(color_matches([cat colorWithName:@"TestGamutAll" displayGamut:0 deviceIdiom:0 appearanceName:nil], "TestGamutAll", 0.4, 0.4, 0.4, 1.0), "gamut=0 picks sRGB over Universal");
        test_check(color_matches([cat colorWithName:@"TestGamutAll" displayGamut:1 deviceIdiom:0 appearanceName:nil], "TestGamutAll", 0.6, 0.6, 0.6, 1.0), "gamut=1 picks P3 over Universal and sRGB");
        test_check(color_matches([cat colorWithName:@"TestGamutUnivSrgb" displayGamut:0 deviceIdiom:0 appearanceName:nil], "TestGamutUnivSrgb", 0.45, 0.45, 0.45, 1.0), "gamut=0 picks sRGB over Universal");
        test_check(color_matches([cat colorWithName:@"TestGamutUnivSrgb" displayGamut:1 deviceIdiom:0 appearanceName:nil], "TestGamutUnivSrgb", 0.25, 0.25, 0.25, 1.0), "gamut=1 picks Universal over sRGB fallback");
        test_check(color_matches([cat colorWithName:@"TestGamutSrgbOnly" displayGamut:1 deviceIdiom:0 appearanceName:nil], "TestGamutSrgbOnly", 0.55, 0.55, 0.55, 1.0), "gamut=1 falls back to sRGB when P3 and Universal absent");
        test_check([cat colorWithName:@"TestBadNcomp0" displayGamut:0 deviceIdiom:0 appearanceName:nil] == nil, "COLR ncomp=0 rejected safely");
        test_check([cat colorWithName:@"TestBadNcomp9" displayGamut:0 deviceIdiom:0 appearanceName:nil] == nil, "COLR ncomp=9 rejected safely");

        test_check([cat colorWithName:nil displayGamut:0 deviceIdiom:0 appearanceName:nil] == nil, "nil color name returns nil");
        test_check([cat colorWithName:@"" displayGamut:0 deviceIdiom:0 appearanceName:nil] == nil, "empty color name returns nil");
        test_check([cat imageWithName:@"star" scaleFactor:2.0 displayGamut:0 layoutDirection:0 appearanceName:@"NSAppearanceNameAqua" locale:nil] == nil, "imageWithName returns nil");
        test_check([cat namedVectorGlyphWithName:@"star" scaleFactor:2.0 deviceIdiom:0 layoutDirection:0 glyphSize:0 glyphWeight:0 glyphPointSize:16.0 appearanceName:@"NSAppearanceNameAqua" locale:nil] == nil, "namedVectorGlyphWithName returns nil");
        [cat release];

        test_check(write_cleanroom_car(lightPath, YES), "synthesized light-only .car fixture");
        id lightCat = [[catCls alloc] initWithURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:lightPath]] error:NULL];
        test_check([[lightCat appearanceNames] isEqualToArray:[NSArray arrayWithObject:@"NSAppearanceNameAqua"]], "light-only appearanceNames");
        test_check([lightCat colorWithName:@"TestAquaDark" displayGamut:0 deviceIdiom:0 appearanceName:@"NSAppearanceNameDarkAqua"] == nil,
                   "light-only catalog: DarkAqua request returns nil");
        id lightUI = [lightCat colorWithName:@"TestAquaDark" displayGamut:0 deviceIdiom:0 appearanceName:@"UIAppearanceDark"];
        test_check(color_matches(lightUI, "TestAquaDark", 0.1, 0.2, 0.8, 1.0) && [[lightUI appearance] isEqualToString:@"NSAppearanceNameSystem"],
                   "light-only catalog: UIAppearanceDark request returns the light System color");
        [lightCat release];

        uint8_t badBytes[512];
        memset(badBytes, 0, sizeof(badBytes));
        memcpy(badBytes, "BOMStore", 8);
        put_be32(badBytes + 8, 1);
        put_be32(badBytes + 16, 0x7FFFFFFFU); put_be32(badBytes + 20, 64);
        put_be32(badBytes + 24, 0x7FFFFFFFU); put_be32(badBytes + 28, 64);
        [[NSData dataWithBytes:badBytes length:sizeof(badBytes)] writeToFile:[NSString stringWithUTF8String:badPath] atomically:YES];
        id badCat = [[catCls alloc] initWithURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:badPath]] error:NULL];
        test_check(badCat != nil && [[badCat appearanceNames] count] == 0 &&
              [badCat colorWithName:@"TestUniversal" displayGamut:0 deviceIdiom:0 appearanceName:nil] == nil,
              "OOB indexOffset/varsOffset safely yields empty appearances and nil color");
        [badCat release];

        test_check(write_cyclic_car(cycPath), "synthesized cyclic BOM tree fixture");
        id cycCat = [[catCls alloc] initWithURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:cycPath]] error:NULL];
        test_check(cycCat != nil && [[cycCat appearanceNames] count] == 0 &&
              [cycCat colorWithName:@"TestUniversal" displayGamut:0 deviceIdiom:0 appearanceName:nil] == nil,
              "cyclic BOM B-tree terminates safely");
        [cycCat release];
    }

    if (capturedErr) {
        fflush(stderr);
        dup2(savedErr, STDERR_FILENO);
        close(savedErr);
        close(pipefd[1]);
        const char needle[] = "Stub called:";
        const size_t needleLen = sizeof(needle) - 1;
        char win[512];
        size_t keep = 0;
        BOOL sawStub = NO;
        for (;;) {
            ssize_t n = read(pipefd[0], win + keep, sizeof(win) - 1 - keep);
            if (n < 0) {
                if (errno == EINTR) continue;
                break;
            }
            if (n == 0) break;
            size_t total = keep + (size_t)n;
            win[total] = '\0';
            if (strstr(win, needle) != NULL) sawStub = YES;
            keep = (total >= needleLen - 1) ? (needleLen - 1) : total;
            if (keep > 0) memmove(win, win + total - keep, keep);
        }
        close(pipefd[0]);
        test_check(!sawStub, "zero Stub called messages on stderr");
    } else if (savedErr >= 0) {
        close(savedErr);
    }

    unlink(carPath);
    unlink(badPath);
    unlink(cycPath);
    unlink(lightPath);
    return g_fail;
}
