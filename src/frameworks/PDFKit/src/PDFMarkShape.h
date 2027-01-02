// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// The shape of one quadrilateral of a text markup (ISO 32000-1, 12.5.6.10), for drawing it and for the appearance that
// is written into a file.

#import <CoreGraphics/CoreGraphics.h>
#include <math.h>

// The points of a quadrilateral are in the order top left, top right, bottom left, bottom right of its text, as files
// write them, or around the outline from the bottom left, the order of ISO 32000-1 (GUESS). Filled as shape[0], [1],
// [3], [2]: a highlight is the upright box around them; a line lies along the bottom or through the middle, a fourteenth
// of the height thick and at least 1 point (GUESS). NO when there is nothing that can be filled.
static inline BOOL DarlingPDFMarkShape(BOOL highlight, BOOL strikeOut, const CGPoint quad[4], CGPoint shape[4])
{
    CGPoint p[4] = {quad[0], quad[1], quad[2], quad[3]};
    for (int i = 0; i < 4; i++) {
        if (!isfinite(p[i].x) || !isfinite(p[i].y))
            return NO;
    }
    if (!highlight) {
        // around the outline, the two sides point opposite ways
        if ((p[1].x - p[0].x) * (p[3].x - p[2].x) + (p[1].y - p[0].y) * (p[3].y - p[2].y) < 0) {
            CGPoint left = p[0], right = p[1];
            p[0] = p[3], p[1] = p[2], p[2] = left, p[3] = right;
        }
        CGFloat dx = p[0].x - p[2].x, dy = p[0].y - p[2].y, height = hypot(dx, dy);
        if (!(height > 0 && isfinite(height)))
            return NO;
        CGFloat thickness = height / 14 > 1 ? height / 14 : 1;
        CGFloat lift = strikeOut ? (height - thickness) / 2 : 0;
        dx /= height, dy /= height;
        CGPoint left = p[2], right = p[3];
        shape[0] = CGPointMake(left.x + dx * (lift + thickness), left.y + dy * (lift + thickness));
        shape[1] = CGPointMake(right.x + dx * (lift + thickness), right.y + dy * (lift + thickness));
        shape[2] = CGPointMake(left.x + dx * lift, left.y + dy * lift);
        shape[3] = CGPointMake(right.x + dx * lift, right.y + dy * lift);
    }
    CGFloat minX = p[0].x, minY = p[0].y, maxX = p[0].x, maxY = p[0].y;
    for (int i = 1; i < 4; i++) {
        const CGPoint *from = highlight ? p : shape;
        minX = from[i].x < minX ? from[i].x : minX, maxX = from[i].x > maxX ? from[i].x : maxX;
        minY = from[i].y < minY ? from[i].y : minY, maxY = from[i].y > maxY ? from[i].y : maxY;
    }
    if (highlight) {
        shape[0] = CGPointMake(minX, maxY);
        shape[1] = CGPointMake(maxX, maxY);
        shape[2] = CGPointMake(minX, minY);
        shape[3] = CGPointMake(maxX, minY);
    }
    for (int i = 0; i < 4; i++) {
        if (!isfinite(shape[i].x) || !isfinite(shape[i].y))
            return NO;
    }
    return isfinite(maxX - minX) && isfinite(maxY - minY);
}
