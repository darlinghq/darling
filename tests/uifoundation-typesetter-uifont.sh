#!/usr/bin/env bash
# Layout with a UIFont (AppKit's wrapper of an NSFont) as the font attribute. -[NSLayoutManager _layoutFontForFont:]
# and the typesetter's calls of the cached -positionOfGlyph:precededByGlyph:isNominal: are cut out of the sources
# and compiled on the host with mock classes. Needs clang and the GCC Objective-C runtime (libobjc).
# Usage: tests/uifoundation-typesetter-uifont.sh [NSLayoutManager.m [NSTypesetter_concrete.m]]
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
dir=$root/src/private-frameworks/UIFoundation/src
layout_manager=${1:-$dir/NSLayoutManager.m}
typesetter=${2:-$dir/NSTypesetter_concrete.m}

awk 'index($0, "- (NSFont *) _layoutFontForFont: (NSFont *) font {") == 1 { on = 1; found = 1 } on { print }
    on && /^}/ { on = 0 } END { exit !found }' "$layout_manager" >"$temp/layout-font.inc" ||
    { echo "BUILD FAILED: no -_layoutFontForFont:" >&2; exit 2; }
# every call of the cached method, from its name to its last argument
awk '{ line = $0 }
    !on && (i = index(line, "_positionOfGlyph(_font,")) { on = 1; line = substr(line, i) }
    on { if (j = index(line, "&isNominal)")) { print substr(line, 1, j + 10) ";"; on = 0; calls++ } else print line }
    END { exit calls != 4 }' "$typesetter" >"$temp/calls.inc" ||
    { echo "BUILD FAILED: not 4 calls of _positionOfGlyph" >&2; exit 2; }

cat >"$temp/probe.m" <<'PROBE'
#include <stdio.h>
#include <stddef.h>
#include <string.h>

typedef signed char BOOL;
#define YES ((BOOL) 1)
#define NO ((BOOL) 0)
#define nil ((id) 0)
typedef unsigned int NSGlyph;
#define NSNullGlyph 0
typedef struct { double x, y; } NSPoint;
typedef enum { NSFontDefaultRenderingMode } NSFontRenderingMode;
extern id class_createInstance(Class cls, size_t extraBytes);
extern signed char class_respondsToSelector(Class cls, SEL selector);
extern const char *sel_getName(SEL selector);

@interface NSObject { @public Class isa; }
+ (id) alloc;
- (BOOL) respondsToSelector: (SEL) selector;
@end
@implementation NSObject
+ (id) alloc { return class_createInstance(self, 0); }
- (BOOL) respondsToSelector: (SEL) selector { return class_respondsToSelector(isa, selector) != 0; }
@end

@interface NSFont : NSObject {
@public
    NSFont *screen;
}
- (NSFont *) screenFontWithRenderingMode: (NSFontRenderingMode) mode;
@end
@implementation NSFont
- (NSFont *) screenFontWithRenderingMode: (NSFontRenderingMode) mode { return screen; }
@end

@interface UIFont : NSObject {
@public
    NSFont *wrapped;
}
- (NSFont *) _wrappedFont;
- (NSFont *) screenFontWithRenderingMode: (NSFontRenderingMode) mode;
@end
@implementation UIFont
- (NSFont *) _wrappedFont { return wrapped; }
// forwarded to the wrapped font
- (NSFont *) screenFontWithRenderingMode: (NSFontRenderingMode) mode { return [wrapped screenFontWithRenderingMode: mode]; }
@end

@interface NSLayoutManager : NSObject {
@public
    BOOL _doesNotUseScreenFonts;
}
- (NSFont *) _layoutFontForFont: (NSFont *) font;
@end
@implementation NSLayoutManager
#include "layout-font.inc"
@end

static int checks, failures;
#define CHECK(x) do { checks++; if (!(x)) { failures++; printf("FAIL: line %d: %s\n", __LINE__, #x); } } while (0)

// what the forwarder of a UIFont needs: the selector of the method it stands for
static NSPoint record(NSFont *font, SEL selector, NSGlyph glyph, NSGlyph previous, BOOL *isNominal) {
    CHECK(selector != 0 && strcmp(sel_getName(selector), "positionOfGlyph:precededByGlyph:isNominal:") == 0);
    return (NSPoint){0, 0};
}

static void callCachedMethod(void) {
    NSPoint (*_positionOfGlyph)(NSFont *, SEL, NSGlyph, NSGlyph, BOOL *) = record;
    NSFont *_font = [NSFont alloc];
    NSGlyph glyph = 1, _previousGlyph = NSNullGlyph;
    BOOL isNominal = YES;
#include "calls.inc"
}

int main(void) {
    NSFont *plain = [NSFont alloc], *screen = [NSFont alloc], *noScreen = [NSFont alloc];
    plain->screen = screen;
    UIFont *wrapper = [UIFont alloc], *noScreenWrapper = [UIFont alloc];
    wrapper->wrapped = plain;
    noScreenWrapper->wrapped = noScreen;
    NSLayoutManager *manager = [NSLayoutManager alloc];

    CHECK([manager _layoutFontForFont: nil] == nil);
    CHECK([manager _layoutFontForFont: plain] == screen);
    CHECK([manager _layoutFontForFont: (NSFont *) wrapper] == screen);
    CHECK([manager _layoutFontForFont: (NSFont *) noScreenWrapper] == noScreen);
    manager->_doesNotUseScreenFonts = YES;
    CHECK([manager _layoutFontForFont: plain] == plain);
    CHECK([manager _layoutFontForFont: (NSFont *) wrapper] == plain);
    callCachedMethod();

    if (checks != 10) {
        printf("FAIL: %d checks ran, 10 expected\n", checks);
        return 1;
    }
    printf("%s uifoundation-typesetter-uifont\n", failures ? "FAIL:" : "PASS");
    return failures != 0;
}
PROBE
clang -g -fobjc-runtime=gcc -Wno-objc-root-class -I"$temp" "$temp/probe.m" -lobjc -o "$temp/probe" ||
    { echo "BUILD FAILED" >&2; exit 2; }
"$temp/probe"
