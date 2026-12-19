/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import "GKInternal.h"
#include <math.h>

static vector_float2 gkSafeNormalize(vector_float2 v)
{
    float len = hypotf(v.x, v.y);
    if (len < 1e-6f) {
        return (vector_float2){0.0f, 0.0f};
    }
    return v / len;
}

static vector_float2 gkOutwardNormal(vector_float2 a, vector_float2 b, float windingSign)
{
    vector_float2 d = gkSafeNormalize(b - a);
    return (vector_float2){d.y * windingSign, -d.x * windingSign};
}

float GKPolygonSignedArea(GKPolygonObstacle *obs)
{
    NSUInteger n = [obs vertexCount];
    float area = 0.0f;
    for (NSUInteger i = 0; i < n; i++) {
        vector_float2 a = [obs vertexAtIndex:i];
        vector_float2 b = [obs vertexAtIndex:(i + 1) % n];
        area += (a.x * b.y - b.x * a.y);
    }
    return area;
}

vector_float2 GKExtrudePolygonVertex(GKPolygonObstacle *obs, NSUInteger idx, float windingSign, float bufferRadius)
{
    NSUInteger n = [obs vertexCount];
    vector_float2 prev = [obs vertexAtIndex:(idx + n - 1) % n];
    vector_float2 curr = [obs vertexAtIndex:idx];
    vector_float2 next = [obs vertexAtIndex:(idx + 1) % n];

    vector_float2 n1 = gkOutwardNormal(prev, curr, windingSign);
    vector_float2 n2 = gkOutwardNormal(curr, next, windingSign);
    vector_float2 bisector = gkSafeNormalize(n1 + n2);
    if (hypotf(bisector.x, bisector.y) < 1e-6f) {
        bisector = n1;
    }

    float denom = simd_dot(bisector, n1);
    if (denom < 0.5f) {
        denom = 0.5f;
    }
    float dist = (bufferRadius > 0.0f) ? ((bufferRadius + 1e-3f) / denom) : 1e-3f;
    return curr + bisector * dist;
}

static float gkPointToSegmentDistSq(vector_float2 p, vector_float2 a, vector_float2 b)
{
    vector_float2 ab = b - a;
    float lenSq = simd_dot(ab, ab);
    if (lenSq < 1e-12f) {
        vector_float2 d = p - a;
        return simd_dot(d, d);
    }
    float t = simd_dot(p - a, ab) / lenSq;
    if (t < 0.0f) {
        t = 0.0f;
    } else if (t > 1.0f) {
        t = 1.0f;
    }
    vector_float2 closest = a + ab * t;
    vector_float2 diff = p - closest;
    return simd_dot(diff, diff);
}

static float gkCross2(vector_float2 a, vector_float2 b)
{
    return a.x * b.y - a.y * b.x;
}

static BOOL gkOnSegment(vector_float2 p, vector_float2 a, vector_float2 b)
{
    return p.x >= fminf(a.x, b.x) - 1e-5f && p.x <= fmaxf(a.x, b.x) + 1e-5f &&
           p.y >= fminf(a.y, b.y) - 1e-5f && p.y <= fmaxf(a.y, b.y) + 1e-5f;
}

static BOOL gkSegmentsIntersect(vector_float2 p1, vector_float2 p2, vector_float2 q1, vector_float2 q2)
{
    float d1 = gkCross2(q2 - q1, p1 - q1);
    float d2 = gkCross2(q2 - q1, p2 - q1);
    float d3 = gkCross2(p2 - p1, q1 - p1);
    float d4 = gkCross2(p2 - p1, q2 - p1);

    if (((d1 > 0.0f && d2 < 0.0f) || (d1 < 0.0f && d2 > 0.0f)) &&
        ((d3 > 0.0f && d4 < 0.0f) || (d3 < 0.0f && d4 > 0.0f))) {
        return YES;
    }
    float tol1 = 1e-5f * fmaxf(1.0f, hypotf(q2.x - q1.x, q2.y - q1.y));
    float tol2 = 1e-5f * fmaxf(1.0f, hypotf(p2.x - p1.x, p2.y - p1.y));
    if (fabsf(d1) <= tol1 && gkOnSegment(p1, q1, q2)) return YES;
    if (fabsf(d2) <= tol1 && gkOnSegment(p2, q1, q2)) return YES;
    if (fabsf(d3) <= tol2 && gkOnSegment(q1, p1, p2)) return YES;
    if (fabsf(d4) <= tol2 && gkOnSegment(q2, p1, p2)) return YES;
    return NO;
}

static float gkSegmentDistSq(vector_float2 p1, vector_float2 p2, vector_float2 q1, vector_float2 q2)
{
    if (gkSegmentsIntersect(p1, p2, q1, q2)) {
        return 0.0f;
    }
    float m1 = gkPointToSegmentDistSq(p1, q1, q2);
    float m2 = gkPointToSegmentDistSq(p2, q1, q2);
    float m3 = gkPointToSegmentDistSq(q1, p1, p2);
    float m4 = gkPointToSegmentDistSq(q2, p1, p2);
    return fminf(fminf(m1, m2), fminf(m3, m4));
}

static BOOL gkPointInPolygon(vector_float2 p, GKPolygonObstacle *obs)
{
    NSUInteger n = [obs vertexCount];
    BOOL inside = NO;
    for (NSUInteger i = 0, j = n - 1; i < n; j = i++) {
        vector_float2 vi = [obs vertexAtIndex:i];
        vector_float2 vj = [obs vertexAtIndex:j];
        if (((vi.y > p.y) != (vj.y > p.y)) &&
            (p.x < (vj.x - vi.x) * (p.y - vi.y) / (vj.y - vi.y) + vi.x)) {
            inside = !inside;
        }
    }
    return inside;
}

BOOL GKSegmentBlockedByObstacle(vector_float2 p, vector_float2 q, GKPolygonObstacle *obs, float radius)
{
    NSUInteger n = [obs vertexCount];
    if (n < 3) {
        return NO;
    }
    if (gkPointInPolygon(p, obs) || gkPointInPolygon(q, obs) || gkPointInPolygon((p + q) * 0.5f, obs)) {
        return YES;
    }

    float rThresh = (radius > 1e-4f) ? (radius - 1e-4f) : 0.0f;
    float rThreshSq = rThresh * rThresh;
    for (NSUInteger i = 0; i < n; i++) {
        vector_float2 a = [obs vertexAtIndex:i];
        vector_float2 b = [obs vertexAtIndex:(i + 1) % n];
        if (rThresh <= 0.0f) {
            if (gkSegmentsIntersect(p, q, a, b)) {
                return YES;
            }
        } else {
            if (gkSegmentDistSq(p, q, a, b) < rThreshSq) {
                return YES;
            }
        }
    }
    return NO;
}
