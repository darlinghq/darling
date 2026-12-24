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


// Colour spaces from the chromaticities and transfer functions of video standards. Each is made as an ICC profile
// (ICC.1:2010): the primaries as a matrix to XYZ (SMPTE RP 177), adapted to D50 with the Bradford matrix of annex E,
// and the inverse of the transfer function as a parametric curve of type 4.
// The errors are our choice, as the public documentation names none; kvImagePrintDiagnosticsToConsole prints nothing.
// vImage's converters tell colour spaces apart by name, so they take an RGB one made here for sRGB and a gray one for
// gamma 2.2.

/* Keep runtime NULL argument checks intact under -O2. */
#define VIMAGE_NON_NULL(...)
#include <Accelerate/vImage.h>
#include <math.h>
#include <string.h>

typedef double Matrix[3][3];
typedef struct { uint8_t bytes[1024]; size_t size, tag; bool overflow; } Profile;

static const double D50[3] = { 0.9642, 1, 0.8249 };

static void put(Profile *p, size_t at, uint32_t value) {
    for (int i = 0; i < 4; i++)
        p->bytes[at + i] = (uint8_t)(value >> (24 - 8 * i));
}

static void append(Profile *p, uint32_t value) {
    put(p, p->size, value);
    p->size += 4;
}

static void append_fixed(Profile *p, double value) { // s15Fixed16Number
    if (!(fabs(value) < 32767)) { // or NaN
        p->overflow = true;
        value = 0;
    }
    append(p, (uint32_t)(int32_t)lround(value * 65536));
}

// Enters a tag of the given type at the current end of the profile in the tag table.
static void begin(Profile *p, uint32_t signature, uint32_t type) {
    put(p, p->tag, signature);
    put(p, p->tag + 4, (uint32_t)p->size);
    append(p, type);
    append(p, 0);
}

static void end(Profile *p) {
    put(p, p->tag + 8, (uint32_t)p->size - ((uint32_t)p->bytes[p->tag + 6] << 8 | p->bytes[p->tag + 7]));
    p->tag += 12;
}

static void text(Profile *p, uint32_t signature, const char *ascii) { // an even number of characters
    begin(p, signature, 'mluc');
    append(p, 1);
    append(p, 12);
    append(p, 'enUS');
    append(p, (uint32_t)strlen(ascii) * 2);
    append(p, 28);
    for (; *ascii; ascii += 2)
        append(p, (uint32_t)ascii[0] << 16 | (uint8_t)ascii[1]);
    end(p);
}

static void xyz(Profile *p, uint32_t signature, double x, double y, double z) {
    begin(p, signature, 'XYZ ');
    append_fixed(p, x);
    append_fixed(p, y);
    append_fixed(p, z);
    end(p);
}

static bool invert(const Matrix m, Matrix out) {
    double determinant = 0;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            int a = (j + 1) % 3, b = (j + 2) % 3, c = (i + 1) % 3, d = (i + 2) % 3;
            out[i][j] = m[a][c] * m[b][d] - m[a][d] * m[b][c];
        }
    for (int i = 0; i < 3; i++)
        determinant += m[0][i] * out[i][0];
    for (int i = 0; i < 9; i++)
        out[i / 3][i % 3] /= determinant;
    return isfinite(1 / determinant);
}

static void multiply(const Matrix a, const Matrix b, Matrix out) {
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            out[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
}

// The Bradford adaptation from the white point (x, y) to D50.
static bool adaptation(double x, double y, Matrix out) {
    static const Matrix bradford = {
        { 0.8951, 0.2664, -0.1614 }, { -0.7502, 1.7135, 0.0367 }, { 0.0389, -0.0685, 1.0296 } };
    const double white[3] = { x / y, 1, (1 - x - y) / y };
    Matrix inverse, scaled;
    invert(bradford, inverse);
    for (int i = 0; i < 3; i++) {
        double from = 0, to = 0;
        for (int j = 0; j < 3; j++) {
            from += bradford[i][j] * white[j];
            to += bradford[i][j] * D50[j];
        }
        if (!(from > 0) || !isfinite(from))
            return false;
        for (int j = 0; j < 3; j++)
            scaled[i][j] = bradford[i][j] * to / from;
    }
    multiply(inverse, scaled, out);
    return true;
}

// Y = (a X + b)^g + e from X = d on, c X + f below: the inverse of the function in vImage.h.
static bool curve(Profile *p, uint32_t signature, const vImageTransferFunction *tf) {
    const double cutoff = fmax(tf->cutoff, 0), base = tf->c1 * cutoff + tf->c2;
    const double scale = pow(tf->c1, -tf->gamma) / tf->c0;
    if (!(tf->c0 > 0 && tf->c1 > 0 && tf->gamma > 0 && base >= 0) || !isfinite(tf->cutoff) ||
        (cutoff > 0 && !(tf->c4 > 0)))
        return false;
    begin(p, signature, 'para');
    append(p, 4 << 16);
    append_fixed(p, 1 / tf->gamma);
    append_fixed(p, scale);
    append_fixed(p, -tf->c3 * scale);
    append_fixed(p, cutoff > 0 ? 1 / tf->c4 : 0);
    append_fixed(p, tf->c0 * pow(base, tf->gamma) + tf->c3);
    append_fixed(p, -tf->c2 / tf->c1);
    append_fixed(p, cutoff > 0 ? -tf->c5 / tf->c4 : 0);
    end(p);
    return true;
}

static CGColorSpaceRef color_space(const vImageRGBPrimaries *rgb, double whiteX, double whiteY,
                                   const vImageTransferFunction *tf, CGColorRenderingIntent intent, vImage_Flags flags,
                                   vImage_Error *error) {
    vImage_Error ignored;
    error = error ? error : &ignored;
    *error = kvImageUnknownFlagsBit;
    if (flags & ~(vImage_Flags)kvImagePrintDiagnosticsToConsole)
        return NULL;

    *error = kvImageInvalidParameter;
    const uint32_t tags = rgb ? 10 : 5;
    Profile p = { .size = 128 + 4 + tags * 12, .tag = 128 + 4 };
    Matrix chad, colorants;
    if (!adaptation(whiteX, whiteY, chad))
        return NULL;
    text(&p, 'desc', "vImage");
    text(&p, 'cprt', "None");
    xyz(&p, 'wtpt', D50[0], D50[1], D50[2]);
    begin(&p, 'chad', 'sf32');
    for (int i = 0; i < 9; i++)
        append_fixed(&p, chad[i / 3][i % 3]);
    end(&p);
    if (rgb) {
        const double x[3] = { rgb->red_x, rgb->green_x, rgb->blue_x }, y[3] = { rgb->red_y, rgb->green_y, rgb->blue_y };
        const Matrix primaries = { { x[0], x[1], x[2] }, { y[0], y[1], y[2] },
                                   { 1 - x[0] - y[0], 1 - x[1] - y[1], 1 - x[2] - y[2] } };
        const double white[3] = { whiteX, whiteY, 1 - whiteX - whiteY };
        Matrix inverse, scaled;
        if (!invert(primaries, inverse))
            return NULL;
        for (int i = 0; i < 3; i++) { // so that red, green and blue add up to white
            const double sum = inverse[i][0] * white[0] + inverse[i][1] * white[1] + inverse[i][2] * white[2];
            for (int j = 0; j < 3; j++)
                scaled[j][i] = primaries[j][i] * sum / whiteY;
        }
        multiply(chad, scaled, colorants);
        static const uint32_t names[3][2] = { { 'rXYZ', 'rTRC' }, { 'gXYZ', 'gTRC' }, { 'bXYZ', 'bTRC' } };
        for (int i = 0; i < 3; i++) {
            xyz(&p, names[i][0], colorants[0][i], colorants[1][i], colorants[2][i]);
            if (!curve(&p, names[i][1], tf))
                return NULL;
        }
    } else if (!curve(&p, 'kTRC', tf)) {
        return NULL;
    }
    if (p.overflow)
        return NULL;

    put(&p, 0, (uint32_t)p.size);
    put(&p, 8, 0x04200000); // version 4.2
    put(&p, 12, 'mntr');
    put(&p, 16, rgb ? 'RGB ' : 'GRAY');
    put(&p, 20, 'XYZ ');
    put(&p, 24, 2026 << 16 | 1);
    put(&p, 28, 1 << 16);
    put(&p, 36, 'acsp');
    put(&p, 64, intent == kCGRenderingIntentRelativeColorimetric ? 1 : intent == kCGRenderingIntentSaturation ? 2 :
                intent == kCGRenderingIntentAbsoluteColorimetric ? 3 : 0);
    put(&p, 68, 0xf6d6); // D50
    put(&p, 72, 0x10000);
    put(&p, 76, 0xd32d);
    put(&p, 128, tags);

    CFDataRef data = CFDataCreate(NULL, p.bytes, (CFIndex)p.size);
    CGColorSpaceRef space = data ? CGColorSpaceCreateWithICCData(data) : NULL;
    if (data)
        CFRelease(data);
    *error = space ? kvImageNoError : kvImageInternalError;
    return space;
}

CGColorSpaceRef vImageCreateRGBColorSpaceWithPrimariesAndTransferFunction(const vImageRGBPrimaries *primaries,
        const vImageTransferFunction *tf, CGColorRenderingIntent intent, vImage_Flags flags, vImage_Error *error) {
    if (!primaries || !tf) {
        if (error)
            *error = kvImageNullPointerArgument;
        return NULL;
    }
    return color_space(primaries, primaries->white_x, primaries->white_y, tf, intent, flags, error);
}

CGColorSpaceRef vImageCreateMonochromeColorSpaceWithWhitePointAndTransferFunction(const vImageWhitePoint *whitePoint,
        const vImageTransferFunction *tf, CGColorRenderingIntent intent, vImage_Flags flags, vImage_Error *error) {
    if (!whitePoint || !tf) {
        if (error)
            *error = kvImageNullPointerArgument;
        return NULL;
    }
    return color_space(NULL, whitePoint->white_x, whitePoint->white_y, tf, intent, flags, error);
}
