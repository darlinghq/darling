// Copyright (C) 2026 Lubos Dolezel
//
// MDLTexture: an image read by name, a cube texture made of one image that holds the six faces one under the other or
// of six images, the dimensions, channels and flags, and the texels with the origin at the top or at the bottom
// (each face of a cube turned over on its own). The expectations follow the documented API of MDLTexture: a cube's
// texels are the faces in the order +x, -x, +y, -y, +z, -z, and the images are found by name in a bundle.
//
// The test writes its images (PNG files of generated pixels) into a temporary directory and finds them there as the
// resources of a bundle.
//
//   guest-cc.sh -a x86_64 -o modelio-texture tests/modelio-texture.m -fno-objc-arc -framework Foundation -framework ModelIO -framework CoreGraphics -framework ImageIO
//
// Exits 0 if everything passed, 1 on failure.
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <ImageIO/ImageIO.h>
#import <ModelIO/ModelIO.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); failures++; } } while (0)

// A face of size x size pixels: the top row has the colour (r, 0, 0) and the bottom row (0, 0, b), the rows between are
// (r, 0, b); the faces of a strip differ in r
static void fillFace(uint8_t *pixels, size_t stride, int size, uint8_t red, uint8_t blue) {
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            uint8_t *p = pixels + y * stride + x * 4;
            // BGRA premultiplied, as the bitmap context takes it
            p[0] = y == 0 ? 0 : blue;
            p[1] = 0;
            p[2] = y == size - 1 ? 0 : red;
            p[3] = 255;
        }
    }
}

static BOOL writePNG(NSString *path, int width, int height, void (^fill)(uint8_t *pixels, size_t stride)) {
    CGColorSpaceRef colorSpace = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, 0, colorSpace, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
    CGColorSpaceRelease(colorSpace);
    fill(CGBitmapContextGetData(context), CGBitmapContextGetBytesPerRow(context));
    CGImageRef image = CGBitmapContextCreateImage(context);
    CGContextRelease(context);
    NSMutableData *data = [NSMutableData data];
    CGImageDestinationRef destination = CGImageDestinationCreateWithData((CFMutableDataRef) data, CFSTR("public.png"), 1, NULL);
    CGImageDestinationAddImage(destination, image, NULL);
    BOOL ok = CGImageDestinationFinalize(destination);
    CFRelease(destination);
    CGImageRelease(image);
    return ok && [data writeToFile:path atomically:YES];
}

// The RGBA pixel (x, y) of the texels
static const uint8_t *pixelAt(NSData *texels, NSInteger rowStride, int x, int y) {
    return (const uint8_t *) texels.bytes + y * rowStride + x * 4;
}

int main(void) {
    @autoreleasepool {
        NSString *directory = [NSTemporaryDirectory() stringByAppendingPathComponent:@"modelio-texture-test"];
        [[NSFileManager defaultManager] createDirectoryAtPath:directory withIntermediateDirectories:YES attributes:nil error:NULL];
        const int size = 4;

        // a strip of six faces, face k with red 10 * (k + 1) and blue 200
        BOOL ok = writePNG([directory stringByAppendingPathComponent:@"strip.png"], size, size * 6, ^(uint8_t *pixels, size_t stride) {
            for (int face = 0; face < 6; face++)
                fillFace(pixels + face * size * stride, stride, size, 10 * (face + 1), 200);
        });
        for (int face = 0; face < 6 && ok; face++) {
            ok = writePNG([directory stringByAppendingPathComponent:[NSString stringWithFormat:@"face%d.png", face]], size, size, ^(uint8_t *pixels, size_t stride) {
                fillFace(pixels, stride, size, 10 * (face + 1), 200);
            });
        }
        ok = ok && writePNG([directory stringByAppendingPathComponent:@"wide.png"], 8, 4, ^(uint8_t *pixels, size_t stride) {
            fillFace(pixels, stride, 4, 77, 99);
            fillFace(pixels + 16, stride, 4, 77, 99);
        });
        CHECK(ok, "the test images were written");
        NSBundle *bundle = [NSBundle bundleWithPath:directory];

        // an image by name
        MDLTexture *wide = [MDLTexture textureNamed:@"wide" bundle:bundle];
        CHECK(wide != nil, "an image is found by name");
        CHECK(wide.dimensions.x == 8 && wide.dimensions.y == 4 && wide.channelCount == 4 && !wide.isCube && wide.hasAlphaValues, "its dimensions and channels");
        CHECK(wide.channelEncoding == MDLTextureChannelEncodingUInt8 && wide.rowStride == 32 && wide.mipLevelCount == 1, "8-bit channels, 32 bytes a row, one level");
        CHECK([MDLTexture textureNamed:@"missing" bundle:bundle] == nil, "a missing image gives no texture");
        NSData *top = [wide texelDataWithTopLeftOrigin];
        CHECK(top.length == 32 * 4 && pixelAt(top, 32, 0, 0)[0] == 77 && pixelAt(top, 32, 0, 0)[2] == 0 && pixelAt(top, 32, 0, 3)[2] == 99 && pixelAt(top, 32, 0, 3)[0] == 0,
              "the first row is the top of the image, in RGBA order");
        NSData *bottom = [wide texelDataWithBottomLeftOrigin];
        CHECK(pixelAt(bottom, 32, 0, 0)[2] == 99 && pixelAt(bottom, 32, 0, 3)[0] == 77, "with the bottom left origin the rows are turned over");

        // a cube from one image
        MDLTexture *cube = [MDLTexture textureCubeWithImagesNamed:@[@"strip"] bundle:bundle];
        CHECK(cube != nil && cube.isCube, "a cube from one image");
        CHECK(cube.dimensions.x == size && cube.dimensions.y == size * 6, "the dimensions of the strip: %dx%d", cube.dimensions.x, cube.dimensions.y);
        NSData *faces = [cube texelDataWithTopLeftOrigin];
        BOOL stripOk = faces.length == (NSUInteger) cube.rowStride * size * 6;
        for (int face = 0; face < 6 && stripOk; face++)
            stripOk = pixelAt(faces, cube.rowStride, 1, face * size + 1)[0] == 10 * (face + 1) && pixelAt(faces, cube.rowStride, 1, face * size + 1)[2] == 200;
        CHECK(stripOk, "the faces are in the order of the strip");
        NSData *flipped = [cube texelDataWithBottomLeftOrigin];
        // each face is turned over on its own: the top row of face 2 comes last in it, and the faces keep their order
        CHECK(pixelAt(flipped, cube.rowStride, 1, 2 * size + size - 1)[2] == 0 && pixelAt(flipped, cube.rowStride, 1, 2 * size + size - 1)[0] == 30 &&
              pixelAt(flipped, cube.rowStride, 1, 2 * size)[2] == 200 && pixelAt(flipped, cube.rowStride, 1, 2 * size)[0] == 0 &&
              pixelAt(flipped, cube.rowStride, 1, 2 * size + 1)[0] == 30,
              "a cube's faces are turned over one by one");

        // a cube from six images
        NSMutableArray *names = [NSMutableArray array];
        for (int face = 0; face < 6; face++)
            [names addObject:[NSString stringWithFormat:@"face%d", face]];
        MDLTexture *six = [MDLTexture textureCubeWithImagesNamed:names bundle:bundle];
        CHECK(six != nil && six.isCube && six.dimensions.x == size && six.dimensions.y == size * 6, "a cube from six images");
        CHECK([[six texelDataWithTopLeftOrigin] isEqualToData:faces], "six images give the texels of the strip");

        // what is not a cube
        CHECK([MDLTexture textureCubeWithImagesNamed:@[@"wide"] bundle:bundle] == nil, "an image that is not six faces tall is no cube");
        NSArray *two = @[@"face0", @"face1"];
        CHECK([MDLTexture textureCubeWithImagesNamed:two bundle:bundle] == nil, "two images are no cube");
        CHECK([MDLTexture textureCubeWithImagesNamed:@[] bundle:bundle] == nil, "no images are no cube");

        // a texture from data
        uint8_t raw[2 * 2 * 3] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 };
        MDLTexture *rgb = [[[MDLTexture alloc] initWithData:[NSData dataWithBytes:raw length:sizeof raw] topLeftOrigin:YES name:@"raw"
            dimensions:(vector_int2){ 2, 2 } rowStride:6 channelCount:3 channelEncoding:MDLTextureChannelEncodingUInt8 isCube:NO] autorelease];
        CHECK(rgb != nil && rgb.channelCount == 3 && !rgb.hasAlphaValues && [rgb.name isEqualToString:@"raw"], "a texture from data");
        CHECK([[rgb texelDataWithBottomLeftOrigin] length] == sizeof raw && ((const uint8_t *) [rgb texelDataWithBottomLeftOrigin].bytes)[0] == 7, "its rows turned over");
        MDLTexture *tooShort = [[MDLTexture alloc] initWithData:[NSData dataWithBytes:raw length:5] topLeftOrigin:YES name:@"short"
            dimensions:(vector_int2){ 2, 2 } rowStride:6 channelCount:3 channelEncoding:MDLTextureChannelEncodingUInt8 isCube:NO];
        CHECK(tooShort == nil, "data that is too short for the dimensions is refused");
        MDLTexture *badCube = [[MDLTexture alloc] initWithData:[NSData dataWithBytes:raw length:sizeof raw] topLeftOrigin:YES name:@"badcube"
            dimensions:(vector_int2){ 2, 2 } rowStride:6 channelCount:3 channelEncoding:MDLTextureChannelEncodingUInt8 isCube:YES];
        CHECK(badCube == nil, "a cube that is not six squares tall is refused");

        [[NSFileManager defaultManager] removeItemAtPath:directory error:NULL];
    }
    if (failures == 0)
        printf("PASS\n");
    return failures ? 1 : 0;
}
