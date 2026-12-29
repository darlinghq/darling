/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#import "VNPersonSegmentation.h"
#import <Vision/VNGeneratePersonSegmentationRequest.h>
#import <Vision/VNError.h>
#import <darlinginference/inference.h>
#import <dispatch/dispatch.h>
#import <math.h>

typedef struct {
    NSArray *results;
    id stream;
    float *previous;
    CGRect roi;
    double width, height;
    CGImagePropertyOrientation orientation;
    unsigned cancelGeneration;
} SegmentationState;

static VNImageTransform imageTransform(CGImagePropertyOrientation orientation)
{
    switch (orientation) {
    case kCGImagePropertyOrientationUp: break;
    case kCGImagePropertyOrientationUpMirrored: return (VNImageTransform){.reverseX = true};
    case kCGImagePropertyOrientationDown: return (VNImageTransform){.reverseX = true, .reverseY = true};
    case kCGImagePropertyOrientationDownMirrored: return (VNImageTransform){.reverseY = true};
    case kCGImagePropertyOrientationLeftMirrored: return (VNImageTransform){.swapped = true};
    case kCGImagePropertyOrientationRight: return (VNImageTransform){.swapped = true, .reverseX = true};
    case kCGImagePropertyOrientationRightMirrored:
        return (VNImageTransform){.swapped = true, .reverseX = true, .reverseY = true};
    case kCGImagePropertyOrientationLeft: return (VNImageTransform){.swapped = true, .reverseY = true};
    }
    return (VNImageTransform){0};
}

static const DIModel *personModel(BOOL landscape, NSString **error)
{
    static dispatch_once_t once[2];
    static DIModel *models[2];
    static NSString *messages[2];
    const unsigned index = landscape ? 1 : 0;
    dispatch_once(&once[index], ^{
        NSBundle *bundle = [NSBundle bundleForClass: [VNImageInput class]];
        NSString *name = landscape ? @"person-landscape" : @"person-general";
        NSString *path = [bundle pathForResource: name ofType: @"pseg"];
        if (!path) {
            messages[index] = @"Person segmentation model resource is missing.";
            return;
        }
        char message[160];
        if (di_load([path fileSystemRepresentation], &models[index], message, sizeof(message)) != DI_OK)
            messages[index] = [[NSString alloc] initWithUTF8String: message];
    });
    if (error)
        *error = messages[index];
    return models[index];
}

static NSError *segmentationError(NSInteger code, NSString *message)
{
    NSDictionary *info = message ? @{NSLocalizedDescriptionKey: message} : nil;
    return [NSError errorWithDomain: VNErrorDomain code: code userInfo: info];
}

static void maskDimensions(VNGeneratePersonSegmentationRequestQualityLevel level,
    double uprightWidth, double uprightHeight, unsigned *width, unsigned *height)
{
    // QUIRK: fixed grids selected by level and upright aspect, including portrait fast squares.
    // Evidence: black-box observation on macOS 26.7.3. Test: vision_person_segmentation_masks.
    static const unsigned grids[][2] = {{2016, 1512}, {512, 384}, {256, 192}};
    BOOL portrait = uprightWidth < uprightHeight ||
        (uprightWidth == uprightHeight && level == VNGeneratePersonSegmentationRequestQualityLevelFast);
    *width = grids[level][portrait ? 1 : 0];
    *height = grids[level][portrait ? 0 : 1];
}

// Convert the unit interval to IEEE binary16 with round-to-nearest-even.
static uint16_t halfProbability(float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    unsigned exponent = (bits >> 23) & 255;
    if (exponent < 102)
        return 0;
    unsigned shift = exponent < 113 ? 126 - exponent : 13;
    unsigned significand = bits & 0x7fffff;
    if (exponent < 113)
        significand |= 0x800000;
    unsigned rounded = (significand + (1u << (shift - 1)) - 1 + ((significand >> shift) & 1)) >> shift;
    return (uint16_t)((exponent < 113 ? 0 : (exponent - 112) << 10) + rounded);
}

static CVPixelBufferRef outputBuffer(const float *mask, unsigned width, unsigned height, OSType format,
    BOOL fast)
{
    CVPixelBufferRef buffer = VNCreateMaskBuffer(width, height, format);
    if (!buffer)
        return NULL;
    if (CVPixelBufferLockBaseAddress(buffer, 0) != kCVReturnSuccess) {
        CFRelease(buffer);
        return NULL;
    }
    uint8_t *base = CVPixelBufferGetBaseAddress(buffer);
    size_t stride = CVPixelBufferGetBytesPerRow(buffer);
    unsigned sample = format == kCVPixelFormatType_OneComponent8 ? 1 :
        (format == kCVPixelFormatType_OneComponent16Half ? 2 : 4);
    if (base && stride >= width * sample) {
        for (unsigned y = 0; y < height; ++y) {
            uint8_t *row = base + y * stride;
            for (unsigned x = 0; x < width; ++x) {
                float value = VNUnitProbability(mask[y * width + x]);
                // QUIRK: fast masks use only the ends of the probability range.
                // Evidence: black-box observation on macOS 26.7.3. Test: vision_person_segmentation_masks.
                // GUESS: use a narrow ramp around the threshold, retaining two near-binary ranges.
                if (fast)
                    value = VNFastMaskProbability(value);
                if (sample == 1) {
                    row[x] = (uint8_t)(value * 255 + 0.5f);
                } else if (sample == 2) {
                    uint16_t half = halfProbability(value);
                    memcpy(row + x * sample, &half, sizeof(half));
                } else {
                    memcpy(row + x * sample, &value, sizeof(value));
                }
            }
        }
    }
    CVPixelBufferUnlockBaseAddress(buffer, 0);
    if (!base || stride < width * sample) {
        CFRelease(buffer);
        return NULL;
    }
    return buffer;
}

static void blendPrevious(float *mask, const float *previous, unsigned width, unsigned height)
{
    for (unsigned y = 0; y < height; ++y)
        for (unsigned x = 0; x < width; ++x) {
            size_t i = (size_t)y * width + x;
            size_t above = i - (y ? width : 0), below = i + (y + 1 < height ? width : 0);
            size_t left = i - (x != 0), right = i + (x + 1 < width);
            float prior = (2 * previous[i] + previous[above] + previous[below] +
                previous[left] + previous[right]) / 6;
            if (fabsf(prior - mask[i]) < 0.35f)
                mask[i] += (prior - mask[i]) * 0.2f;
        }
}

static void clearHistory(SegmentationState *state)
{
    free(state->previous);
    state->previous = NULL;
    [state->stream release];
    state->stream = nil;
}

@implementation VNGeneratePersonSegmentationRequest

@synthesize qualityLevel = _qualityLevel;
@synthesize outputPixelFormat = _outputPixelFormat;

- (instancetype)initWithFrameAnalysisSpacing:(CMTime)frameAnalysisSpacing
    completionHandler:(VNRequestCompletionHandler)completionHandler
{
    if ((self = [super initWithFrameAnalysisSpacing: frameAnalysisSpacing completionHandler: completionHandler])) {
        _qualityLevel = VNGeneratePersonSegmentationRequestQualityLevelAccurate;
        _outputPixelFormat = kCVPixelFormatType_OneComponent8;
        _segmentation = calloc(1, sizeof(SegmentationState));
        if (!_segmentation) {
            [self release];
            return nil;
        }
    }
    return self;
}

- (void)setQualityLevel:(VNGeneratePersonSegmentationRequestQualityLevel)qualityLevel
{
    @synchronized (self) {
        _qualityLevel = qualityLevel;
        if (_segmentation && qualityLevel != VNGeneratePersonSegmentationRequestQualityLevelFast)
            clearHistory(_segmentation);
    }
}

// QUIRK: the formats are listed from greatest to least precision.
// Evidence: black-box observation on macOS 26.7.3. Test: vision_person_segmentation_masks.
- (NSArray<NSNumber *> *)supportedOutputPixelFormatsAndReturnError:(NSError **)error
{
    return @[ @(kCVPixelFormatType_OneComponent32Float), @(kCVPixelFormatType_OneComponent16Half),
        @(kCVPixelFormatType_OneComponent8) ];
}

- (NSArray<VNPixelBufferObservation *> *)results
{
    @synchronized (self) {
        SegmentationState *state = _segmentation;
        return [[state->results retain] autorelease];
    }
}

- (void)cancel
{
    SegmentationState *state = _segmentation;
    __atomic_add_fetch(&state->cancelGeneration, 1, __ATOMIC_RELAXED);
}

- (void)dealloc
{
    SegmentationState *state = _segmentation;
    if (state) {
        clearHistory(state);
        [state->results release];
        free(state);
    }
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    VNGeneratePersonSegmentationRequest *copy = [super copyWithZone: zone];
    if (copy) {
        copy->_qualityLevel = _qualityLevel;
        copy->_outputPixelFormat = _outputPixelFormat;
    }
    return copy;
}

- (NSError *)darlingPerformWithInput:(VNImageInput *)input stream:(id)stream
{
    @synchronized (self) {
        SegmentationState *state = _segmentation;
        [state->results release];
        state->results = nil;
        const unsigned generation = __atomic_load_n(&state->cancelGeneration, __ATOMIC_RELAXED);
        CGRect roi = [self regionOfInterest];
        OSType format = _outputPixelFormat;
        VNGeneratePersonSegmentationRequestQualityLevel level = _qualityLevel;
        NSUInteger revision = [self revision];
        BOOL fast = level == VNGeneratePersonSegmentationRequestQualityLevelFast;
        BOOL useHistory = fast && stream != nil;
        if (!useHistory)
            clearHistory(state);
        if (!VNRegionIsInUnitSquare(roi)) {
            clearHistory(state);
            return segmentationError(VNErrorInvalidArgument, nil);
        }
        if (CGRectIsEmpty(roi)) {
            clearHistory(state);
            return segmentationError(VNErrorOperationFailed, nil);
        }
        // QUIRK: an unsupported output format fails at perform time with code 9.
        // Evidence: black-box observation on macOS 26.7.3. Test: vision_person_segmentation_masks.
        if (format != kCVPixelFormatType_OneComponent8 && format != kCVPixelFormatType_OneComponent16Half &&
                format != kCVPixelFormatType_OneComponent32Float)
            return segmentationError(VNErrorInternalError, nil);
        if (revision != 1)
            return segmentationError(VNErrorUnsupportedRevision, nil);
        // GUESS: reject unknown quality levels before choosing a grid.
        if (level > VNGeneratePersonSegmentationRequestQualityLevelFast)
            return segmentationError(VNErrorInvalidArgument, nil);

        VNImagePixels pixels = {0};
        if (![input readPixels: &pixels]) {
            VNReleaseImagePixels(&pixels);
#if defined(__i386__)
            return segmentationError(VNErrorNotImplemented, nil);
#else
            return segmentationError(VNErrorInvalidImage, nil);
#endif
        }

        VNImageTransform transform = imageTransform(pixels.orientation);
        double uprightWidth = transform.swapped ? pixels.originalHeight : pixels.originalWidth;
        double uprightHeight = transform.swapped ? pixels.originalWidth : pixels.originalHeight;
        BOOL accurate = level == VNGeneratePersonSegmentationRequestQualityLevelAccurate;
        unsigned width, height;
        maskDimensions(level, uprightWidth, uprightHeight, &width, &height);

        // GUESS: one history per fast sequence request, keyed by sequence and geometry.
        if (useHistory && (state->stream != stream || state->width != uprightWidth || state->height != uprightHeight ||
                state->orientation != pixels.orientation || !CGRectEqualToRect(state->roi, roi)))
            clearHistory(state);

        NSString *modelError = nil;
        const DIModel *model = personModel(fast && uprightWidth > uprightHeight, &modelError);
        if (!model) {
            VNReleaseImagePixels(&pixels);
            return segmentationError(VNErrorInvalidModel, modelError);
        }

        unsigned mw, mh;
        di_dimensions(model, &mh, &mw);
        const size_t modelCount = (size_t)mw * mh, maskCount = (size_t)width * height;
        float *rgb = malloc(modelCount * 3 * sizeof(float));
        float *map = malloc(modelCount * sizeof(float));
        float *mask = malloc(maskCount * sizeof(float));
        float *guide = accurate ? malloc(maskCount * sizeof(float)) : NULL;
        float *history = NULL;
        NSError *error = nil;
        CVPixelBufferRef buffer = NULL;

        if (!rgb || !map || !mask || (accurate && !guide)) {
            error = segmentationError(VNErrorOutOfMemory, nil);
            goto done;
        }

        VNImageRegion region = {roi.origin.x, 1 - roi.origin.y - roi.size.height, roi.size.width, roi.size.height};
        VNImageGrid modelGrid = VNFitImageGrid(mw, mh, uprightWidth * roi.size.width, uprightHeight * roi.size.height);
        VNImageGrid guideGrid = {width, height, {0, 0, width, height}};
        if (!VNSampleImageGrid(&pixels.view, transform, region, modelGrid, rgb, false) ||
                (guide && !VNSampleImageGrid(&pixels.view, transform, region, guideGrid, guide, true))) {
            error = segmentationError(VNErrorOutOfMemory, nil);
            goto done;
        }
        VNReleaseImagePixels(&pixels);
        pixels.owned = NULL;
        pixels.locked = NULL;
        char message[160];
        NSUInteger available = [[NSProcessInfo processInfo] activeProcessorCount];
        unsigned workers = available ? MIN(available, 4) : 1;
        if (di_run(model, rgb, modelCount * 3, map, modelCount, workers, message, sizeof(message)) != DI_OK) {
            error = segmentationError(VNErrorOperationFailed, [NSString stringWithUTF8String: message]);
            goto done;
        }

        // QUIRK: expand the lower-left-origin ROI to the full output grid. A successful frame
        // always has one observation, including frames without a person. Evidence: black-box
        // observation on macOS 26.7.3. Test: vision_person_segmentation_masks.
        VNReprojectMask(map, modelGrid, mask, width, height);

        if (guide && !VNRefinePersonMask(mask, guide, width, height)) {
            error = segmentationError(VNErrorOutOfMemory, nil);
            goto done;
        }

        // QUIRK: the second repeated fast frame changes slightly, then the mask stabilizes.
        // Evidence: black-box observation on macOS 26.7.3. Test: vision_person_segmentation_masks.
        // GUESS: blend a small neighborhood from the previous raw fast frame to suppress edge jitter.
        // Keep 20% of the prior result at moderate changes, with a cut-off for motion.
        if (state->previous) {
            history = malloc(maskCount * sizeof(float));
            if (!history) {
                error = segmentationError(VNErrorOutOfMemory, nil);
                goto done;
            }
            memcpy(history, mask, maskCount * sizeof(float));
            blendPrevious(mask, state->previous, width, height);
        }
        buffer = outputBuffer(mask, width, height, format, fast);
        if (!buffer) {
#if defined(__i386__)
            error = segmentationError(VNErrorNotImplemented, nil);
#else
            error = segmentationError(VNErrorOperationFailed, nil);
#endif
            goto done;
        }
        if (__atomic_load_n(&state->cancelGeneration, __ATOMIC_RELAXED) != generation) {
            error = segmentationError(VNErrorRequestCancelled, nil);
            goto done;
        }

        VNPixelBufferObservation *observation = [[VNPixelBufferObservation alloc]
            darlingInitWithPixelBuffer: buffer revision: revision];
        if (!observation) {
            error = segmentationError(VNErrorOutOfMemory, nil);
            goto done;
        }
        state->results = [[NSArray alloc] initWithObjects: observation, nil];
        [observation release];
        if (useHistory) {
            clearHistory(state);
            if (history) {
                state->previous = history;
                history = NULL;
            } else {
                state->previous = mask;
                mask = NULL;
            }
            state->stream = [stream retain];
            state->width = uprightWidth;
            state->height = uprightHeight;
            state->orientation = pixels.orientation;
            state->roi = roi;
        }

    done:
        if (buffer)
            CFRelease(buffer);
        VNReleaseImagePixels(&pixels);
        free(guide);
        free(history);
        free(mask);
        free(map);
        free(rgb);
        return error;
    }
}

@end
