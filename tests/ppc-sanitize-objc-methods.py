# Copyright (C) 2027 Lubos Dolezel
# SPDX-License-Identifier: GPL-3.0-or-later
#
# sanitize-objc.py declares the methods an @implementation sends before it defines them: GCC would pass a float as a double
# and take every result for an id. Usage: python3 ppc-sanitize-objc-methods.py <path to sanitize-objc.py>
import os, subprocess, sys, tempfile

SOURCE = '''#import "A.h"
@implementation A
#define ACCESSOR(name) \\
- (float) name { return [self generated]; }
typedef struct { int x; } Local;
// [self onlyInAComment: 1];
- (void) first {
    Local local = {1};
    [self scale: 2 by: 3 of: &local];
    [self takes: local];
    [self handler: nil];
    NSLog(@"[self onlyInAString]; {");
#ifdef EXTRA
    [self extra];
#endif
    if ([self isReady]) { [[self class] shared]; }
}
- (float) scale: (float) a
             by: (double) b of: (const Local *) local { return a; }
- (void) takes: (Local) local {}
- (void) handler: (void (^)(int)) block {}
- (void) onlyInAComment: (int) x {}
- (void) onlyInAString {}
- (float) generated { return 1; }
#ifdef EXTRA
- (double) extra { return 1; }
#else
- (double) other { [self first]; return 1; }
#endif
- (BOOL) isReady; { return YES; }
+ shared { return nil; }
@end

@implementation A (More)
- (int) alone { return [self alone]; }
- (void) uses { [self later]; }
- (long long) later { return 1; }
@end

@implementation B
- (void) nothing { [self nothing]; }
@end
'''
FIRST = '''@interface A (SentBeforeDefinition0)
- (float) scale: (float) a by: (double) b of: (const void *) local;
#ifdef EXTRA
- (double) extra;
#else
#endif
- (BOOL) isReady;
+ shared;
@end
#line 2
'''
SECOND = '''@interface A (SentBeforeDefinition1)
- (long long) later;
@end
#line %d
''' % (SOURCE.split("\n").index("@implementation A (More)") + 1)

with tempfile.TemporaryDirectory() as tmp:
    src, dst = os.path.join(tmp, "src"), os.path.join(tmp, "dst")
    os.makedirs(src)
    with open(os.path.join(src, "A.m"), "w") as f:
        f.write(SOURCE)
    r = subprocess.run([sys.executable, "-I", os.path.abspath(sys.argv[1]), src, dst], capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit("FAIL: %s" % r.stderr)
    with open(os.path.join(dst, "A.m")) as f:
        got = f.read()
    wanted = SOURCE.replace("@implementation A\n", FIRST + "@implementation A\n").replace("@implementation A (More)", SECOND + "@implementation A (More)")
    if got != wanted:
        import difflib
        sys.exit("FAIL:\n" + "".join(difflib.unified_diff(wanted.splitlines(True), got.splitlines(True), "wanted", "got")))
print("PASS")
