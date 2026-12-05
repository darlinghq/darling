/*
 * Host-side boundary checks for conversion to X11's 16-bit size fields.
 * Build and run from the repository root with:
 *   cc -std=c11 -Wall -Wextra -Werror \
 *      -Isrc/external/cocotron/AppKit/X11.backend \
 *      tests/src/x11_size_hint_conversion.c -lm -o /tmp/x11-size-hints
 *   /tmp/x11-size-hints
 */
#include "X11SizeHints.h"

#include <assert.h>
#include <float.h>
#include <math.h>

int main(void) {
    assert(X11MinimumSizeHint(12.25) == 13);
    assert(X11MinimumSizeHint(INFINITY) == 65535);
    assert(X11MinimumSizeHint(DBL_MAX) == 65535);
    assert(X11MinimumSizeHint(-INFINITY) == 1);
    assert(X11MinimumSizeHint(NAN) == 1);

    assert(X11MaximumSizeHint(12.75) == 12);
    assert(X11MaximumSizeHint(INFINITY) == 65535);
    assert(X11MaximumSizeHint(-INFINITY) == 1);
    assert(X11MaximumSizeHint(NAN) == 65535);
    assert(X11MaximumSizeHint(FLT_MAX) == 65535);

    assert(X11FixedSizeHint(12.4) == 12);
    assert(X11FixedSizeHint(12.5) == 13);
    assert(X11FixedSizeHint(INFINITY) == 65535);
    assert(X11FixedSizeHint(-INFINITY) == 1);
    assert(X11FixedSizeHint(NAN) == 1);
    assert(X11FixedSizeHint(DBL_MAX) == 65535);
    return 0;
}
