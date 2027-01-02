// Copyright (C) 2026 Lubos Dolezel
//
// Acquisitions through TWAIN with the installed data source: capability negotiation, the image layout, memory
// and (32-bit) native transfers, both ways of being told that an image is ready, and calls out of order.
// Needs SANE's "test" backend (sane_test_backend.h), or a scanner with --real-scanner.
//
// cc -arch i386 twain_scan.c -framework TWAIN -framework CoreServices -framework ApplicationServices \
//     -framework Carbon -o twain_scan
//
// Native transfers are compared pixel for pixel with a memory transfer of the same scan.
//
// twain_scan [--real-scanner] [-d device] [-t types] [-r dpi] [-f width height] [-x white|black] [-l] [-u]
//   -d  SANE device to use (stored as the source's choice and removed again afterwards)
//   -t  pixel types to scan, digits of TWPT_ values (default 012; those the device lacks are skipped)
//   -r  resolution (default 100), -f frame in inches (default 2 1.5)
//   -x  every pixel must be this color
//   -l  the device does not know the number of lines in advance
//   -u  one acquisition with the source's dialog (ShowUI), no other checks

#include <TWAIN/TWAIN.h>
#include <CoreServices/CoreServices.h>
#ifndef __LP64__
#include <QD/QD.h>
#endif
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sane_test_backend.h"

static int failures;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            printf("FAIL: line %d: %s\n", __LINE__, #condition); \
            failures++; \
        } \
    } while (0)

static TW_IDENTITY app, ds;
static TW_UINT16 notice;    // what the callback got

static double wantedDpi = 100, frameWidth = 2, frameHeight = 1.5;
static const char *fill;
static int unknownLength;

static TW_UINT16 call(TW_UINT32 dg, TW_UINT16 dat, TW_UINT16 msg, void *data)
{
    return DSM_Entry(&app, &ds, dg, dat, msg, (TW_MEMREF)data);
}

static TW_UINT16 condition(void)
{
    TW_STATUS status = { 0xffff, 0 };
    CHECK(call(DG_CONTROL, DAT_STATUS, MSG_GET, &status) == TWRC_SUCCESS);
    return status.ConditionCode;
}

#define CHECK_SEQERROR(dg, dat, msg, data) \
    do { \
        CHECK(call(dg, dat, msg, data) == TWRC_FAILURE); \
        CHECK(condition() == TWCC_SEQERROR); \
    } while (0)

static TW_UINT16 callback(pTW_IDENTITY origin, pTW_IDENTITY dest, TW_UINT32 dg, TW_UINT16 dat, TW_UINT16 msg,
    TW_MEMREF data)
{
    notice = msg;
    return TWRC_SUCCESS;
}

static TW_FIX32 fix(double value)
{
    int32_t v = (int32_t)lround(value * 65536.0);
    TW_FIX32 f = { (TW_INT16)(v >> 16), (TW_UINT16)(v & 0xffff) };
    return f;
}

static double unfix(TW_FIX32 f)
{
    return f.Whole + f.Frac / 65536.0;
}

static TW_UINT16 setCapability(TW_UINT16 cap, TW_UINT16 type, double value)
{
    TW_CAPABILITY request = { cap, TWON_ONEVALUE, NewHandleClear(sizeof(TW_ONEVALUE)) };
    TW_ONEVALUE *one = (TW_ONEVALUE *)*request.hContainer;
    one->ItemType = type;
    if (type == TWTY_FIX32) {
        TW_FIX32 f = fix(value);
        memcpy(&one->Item, &f, sizeof(f));
    } else {
        TW_UINT16 half = (TW_UINT16)(int)value;
        memcpy(&one->Item, &half, sizeof(half));
    }
    TW_UINT16 result = call(DG_CONTROL, DAT_CAPABILITY, MSG_SET, &request);
    DisposeHandle(request.hContainer);
    return result;
}

static double getCurrent(TW_UINT16 cap)
{
    TW_CAPABILITY request = { cap, 0, NULL };
    double value = -12345;
    if (call(DG_CONTROL, DAT_CAPABILITY, MSG_GETCURRENT, &request) != TWRC_SUCCESS) {
        return value;
    }
    CHECK(request.ConType == TWON_ONEVALUE);
    TW_ONEVALUE *one = (TW_ONEVALUE *)*request.hContainer;
    if (one->ItemType == TWTY_FIX32) {
        TW_FIX32 f;
        memcpy(&f, &one->Item, sizeof(f));
        value = unfix(f);
    } else {
        TW_UINT16 half;
        memcpy(&half, &one->Item, sizeof(half));
        value = half;
    }
    DisposeHandle(request.hContainer);
    return value;
}

static int offersPixelType(int wanted)
{
    TW_CAPABILITY request = { ICAP_PIXELTYPE, 0, NULL };
    int found = 0;
    if (call(DG_CONTROL, DAT_CAPABILITY, MSG_GET, &request) != TWRC_SUCCESS) {
        CHECK(!"ICAP_PIXELTYPE");
        return 0;
    }
    CHECK(request.ConType == TWON_ENUMERATION);
    TW_ENUMERATION *list = (TW_ENUMERATION *)*request.hContainer;
    CHECK(list->ItemType == TWTY_UINT16);
    for (TW_UINT32 i = 0; i < list->NumItems; i++) {
        TW_UINT16 item;
        memcpy(&item, list->ItemList + 2 * i, 2);
        found |= item == wanted;
    }
    DisposeHandle(request.hContainer);
    return found;
}

static void checkCapabilities(void)
{
    TW_CAPABILITY request = { CAP_SUPPORTEDCAPS, 0, NULL };
    CHECK(call(DG_CONTROL, DAT_CAPABILITY, MSG_GET, &request) == TWRC_SUCCESS);
    CHECK(request.ConType == TWON_ARRAY);
    TW_ARRAY *list = (TW_ARRAY *)*request.hContainer;
    TW_UINT32 count = list->NumItems;
    CHECK(count >= 10 && count < 64);
    TW_UINT16 caps[64];
    memcpy(caps, list->ItemList, count * 2);
    DisposeHandle(request.hContainer);
    for (TW_UINT32 i = 0; i < count; i++) {
        static const TW_UINT16 messages[] = { MSG_GET, MSG_GETCURRENT, MSG_GETDEFAULT, MSG_QUERYSUPPORT };
        for (int m = 0; m < 4; m++) {
            TW_CAPABILITY each = { caps[i], 0, NULL };
            TW_UINT16 result = call(DG_CONTROL, DAT_CAPABILITY, messages[m], &each);
            if (result != TWRC_SUCCESS) {
                printf("FAIL: capability 0x%x message %u: %u\n", caps[i], messages[m], result);
                failures++;
            } else {
                DisposeHandle(each.hContainer);
            }
        }
    }
    TW_CAPABILITY unknown = { 0x7001, 0, NULL };
    CHECK(call(DG_CONTROL, DAT_CAPABILITY, MSG_GET, &unknown) == TWRC_FAILURE);
    CHECK(condition() == TWCC_CAPUNSUPPORTED);
    CHECK(setCapability(ICAP_PIXELTYPE, TWTY_UINT16, 99) == TWRC_FAILURE);
    CHECK(condition() == TWCC_BADVALUE);
    CHECK(setCapability(CAP_XFERCOUNT, TWTY_INT16, 1) == TWRC_SUCCESS);
    CHECK(getCurrent(CAP_XFERCOUNT) == 1);
}

// Enables the source without its dialog and waits until it says that the image is ready.
static int enable(int useCallback, TW_BOOL showUI)
{
    TW_USERINTERFACE interface = { showUI, showUI, NULL };
    notice = MSG_NULL;
    double start = CFAbsoluteTimeGetCurrent();
    TW_UINT16 result = call(DG_CONTROL, DAT_USERINTERFACE, MSG_ENABLEDS, &interface);
    if (result != TWRC_SUCCESS) {
        printf("FAIL: enable: %u, condition %u\n", result, condition());
        failures++;
        return 0;
    }
    if (useCallback) {
        for (int i = 0; i < 100 && notice == MSG_NULL; i++) {
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, true);
        }
    } else {
        char event[64] = { 0 };    // an EventRecord on the Macintosh; a null event
        TW_EVENT twEvent = { (TW_MEMREF)event, MSG_NULL };
        CHECK(call(DG_CONTROL, DAT_EVENT, MSG_PROCESSEVENT, &twEvent) == TWRC_NOTDSEVENT);
        notice = twEvent.TWMessage;
    }
    printf("enable: %.2f s, notice 0x%x\n", CFAbsoluteTimeGetCurrent() - start, notice);
    return 1;
}

static void disable(void)
{
    TW_USERINTERFACE interface = { 0, 0, NULL };
    CHECK(call(DG_CONTROL, DAT_USERINTERFACE, MSG_DISABLEDS, &interface) == TWRC_SUCCESS);
}

typedef struct {
    int width, height, bits;
    size_t stride;
    uint8_t *pixels;
} Image;

static int sample(const Image *image, int x, int y, int channel)
{
    const uint8_t *row = image->pixels + (size_t)y * image->stride;
    if (image->bits == 1) {
        return row[x / 8] & (0x80 >> (x % 8)) ? 255 : 0;
    }
    return image->bits == 8 ? row[x] : row[x * 3 + channel];
}

// A checksum of the pixels without the padding of the rows.
static uint32_t checksum(const Image *image)
{
    uint32_t hash = 2166136261u;
    for (int y = 0; y < image->height; y++) {
        for (int x = 0; x < image->width; x++) {
            for (int c = 0; c < (image->bits == 24 ? 3 : 1); c++) {
                hash = (hash ^ (uint32_t)sample(image, x, y, c)) * 16777619u;
            }
        }
    }
    return hash;
}

static void checkFill(const Image *image)
{
    if (!fill) {
        return;
    }
    int wanted = strcmp(fill, "white") == 0 ? 255 : 0;
    long wrong = 0;
    for (int y = 0; y < image->height; y++) {
        for (int x = 0; x < image->width; x++) {
            for (int c = 0; c < (image->bits == 24 ? 3 : 1); c++) {
                wrong += sample(image, x, y, c) != wanted;
            }
        }
    }
    if (wrong) {
        printf("FAIL: %ld samples are not %s\n", wrong, fill);
        failures++;
    }
}

static int memoryTransfer(int type, const TW_IMAGEINFO *info, Image *image)
{
    TW_SETUPMEMXFER setup;
    CHECK(call(DG_CONTROL, DAT_SETUPMEMXFER, MSG_GET, &setup) == TWRC_SUCCESS);
    image->bits = type == TWPT_BW ? 1 : type == TWPT_GRAY ? 8 : 24;
    image->width = info->ImageWidth;
    image->stride = ((size_t)image->width * image->bits + 31) / 32 * 4;
    CHECK(setup.MinBufSize == image->stride);
    CHECK(setup.Preferred % image->stride == 0 && setup.Preferred >= setup.MinBufSize);
    TW_UINT32 size = setup.Preferred;
    uint8_t *buffer = malloc(size);

    // A buffer that does not hold one row is refused without losing the image. The first call reads the image.
    double start = CFAbsoluteTimeGetCurrent();
    TW_IMAGEMEMXFER transfer;
    memset(&transfer, 0, sizeof(transfer));
    transfer.Memory.Flags = TWMF_APPOWNS | TWMF_POINTER;
    transfer.Memory.Length = 0;
    transfer.Memory.TheMem = (TW_MEMREF)buffer;
    CHECK(call(DG_IMAGE, DAT_IMAGEMEMXFER, MSG_GET, &transfer) == TWRC_FAILURE);
    CHECK(condition() == TWCC_BADVALUE);

    int rows = 0, strips = 0;
    TW_UINT16 result;
    do {
        transfer.Memory.Length = size;
        result = call(DG_IMAGE, DAT_IMAGEMEMXFER, MSG_GET, &transfer);
        if (result != TWRC_SUCCESS && result != TWRC_XFERDONE) {
            printf("FAIL: memory transfer: %u, condition %u\n", result, condition());
            failures++;
            free(buffer);
            return 0;
        }
        CHECK(transfer.BytesPerRow == image->stride);
        CHECK(transfer.Columns == (TW_UINT32)image->width);
        CHECK(transfer.YOffset == (TW_UINT32)rows);
        CHECK(transfer.BytesWritten == transfer.Rows * transfer.BytesPerRow);
        CHECK(transfer.BytesWritten <= size && transfer.Rows > 0);
        image->pixels = realloc(image->pixels, (size_t)(rows + transfer.Rows) * image->stride);
        memcpy(image->pixels + (size_t)rows * image->stride, buffer, transfer.BytesWritten);
        rows += transfer.Rows;
        strips++;
    } while (result == TWRC_SUCCESS);
    printf("memory transfer: %.2f s, %d strips\n", CFAbsoluteTimeGetCurrent() - start, strips);
    image->height = rows;
    CHECK_SEQERROR(DG_IMAGE, DAT_IMAGEMEMXFER, MSG_GET, &transfer);
    free(buffer);
    return 1;
}

#ifndef __LP64__
// Draws the picture into a 32-bit GWorld and returns it in the layout of a memory transfer of `bits`.
static void drawPicture(PicHandle picture, int bits, int width, int height, Image *image)
{
    // The handle holds the picture in the PICT format, which is big-endian.
    Rect frame = (**picture).picFrame;
    frame.top = CFSwapInt16BigToHost(frame.top);
    frame.left = CFSwapInt16BigToHost(frame.left);
    frame.bottom = CFSwapInt16BigToHost(frame.bottom);
    frame.right = CFSwapInt16BigToHost(frame.right);
    memset(image, 0, sizeof(*image));
    image->bits = bits;
    // The picture's frame is its size at 72 dots per inch (OpenCPicture).
    CHECK(abs(frame.right - frame.left - (int)(width * 72 / wantedDpi)) <= 1);
    CHECK(abs(frame.bottom - frame.top - (int)(height * 72 / wantedDpi)) <= 1);
    image->width = width;
    image->height = height;
    SetRect(&frame, 0, 0, width, height);    // drawn at the scanned resolution
    image->stride = ((size_t)image->width * bits + 31) / 32 * 4;
    GWorldPtr world = NULL;
    CHECK(NewGWorld(&world, 32, &frame, NULL, NULL, 0) == noErr);
    if (!world) {
        return;
    }
    CGrafPtr port;
    GDHandle device;
    GetGWorld(&port, &device);
    SetGWorld(world, NULL);
    PixMapHandle pixels = GetGWorldPixMap(world);
    LockPixels(pixels);
    EraseRect(&frame);
    DrawPicture(picture, &frame);
    const uint8_t *base = (const uint8_t *)GetPixBaseAddr(pixels);
    long rowBytes = GetPixRowBytes(pixels);
    image->pixels = calloc(image->height, image->stride);
    for (int y = 0; y < image->height; y++) {
        const uint8_t *in = base + (size_t)y * rowBytes;
        uint8_t *out = image->pixels + (size_t)y * image->stride;
        for (int x = 0; x < image->width; x++, in += 4) {
            if (bits == 24) {
                memcpy(out + x * 3, in + 1, 3);
            } else if (bits == 8) {
                out[x] = in[1];
            } else if (in[1] >= 128) {
                out[x / 8] |= 0x80 >> (x % 8);
            }
        }
    }
    SetGWorld(port, device);
    DisposeGWorld(world);
}
#endif

static void checkGeometry(int width, int height)
{
    // SANE backends that do not know the length in advance (hand scanners) do not honor the frame either.
    if (unknownLength) {
        return;
    }
    // The device rounds the frame to what it can do.
    double slack = wantedDpi * 0.1 + 8;
    CHECK(fabs(width - frameWidth * wantedDpi) <= slack);
    CHECK(fabs(height - frameHeight * wantedDpi) <= slack);
}

// One acquisition; returns the checksum of its pixels.
static Image reference;    // the last memory transfer, which a picture of the same scan has to reproduce

static uint32_t scan(int type, int native, int useCallback)
{
    printf("-- type %d, %s transfer, %s\n", type, native ? "native" : "memory",
        useCallback ? "callback" : "events");
    CHECK(setCapability(ICAP_XFERMECH, TWTY_UINT16, native ? TWSX_NATIVE : TWSX_MEMORY) == TWRC_SUCCESS);
    if (!enable(useCallback, 0)) {
        return 0;
    }
    CHECK(notice == MSG_XFERREADY);
    TW_USERINTERFACE interface = { 0, 0, NULL };
    CHECK_SEQERROR(DG_CONTROL, DAT_USERINTERFACE, MSG_ENABLEDS, &interface);
    CHECK(setCapability(ICAP_PIXELTYPE, TWTY_UINT16, type) == TWRC_FAILURE);
    CHECK(condition() == TWCC_SEQERROR);
    TW_IMAGELAYOUT layout;
    memset(&layout, 0, sizeof(layout));
    CHECK_SEQERROR(DG_IMAGE, DAT_IMAGELAYOUT, MSG_SET, &layout);
    CHECK(DSM_Entry(&app, NULL, DG_CONTROL, DAT_IDENTITY, MSG_CLOSEDS, (TW_MEMREF)&ds) == TWRC_FAILURE);

    TW_PENDINGXFERS pending = { 0 };
    CHECK(call(DG_CONTROL, DAT_PENDINGXFERS, MSG_GET, &pending) == TWRC_SUCCESS);
    CHECK(pending.Count == 1);
    TW_IMAGEINFO info;
    CHECK(call(DG_IMAGE, DAT_IMAGEINFO, MSG_GET, &info) == TWRC_SUCCESS);
    int bits = type == TWPT_BW ? 1 : type == TWPT_GRAY ? 8 : 24;
    CHECK(info.BitsPerPixel == bits);
    CHECK(info.PixelType == type);
    CHECK(info.SamplesPerPixel == (type == TWPT_RGB ? 3 : 1));
    CHECK(info.BitsPerSample[0] == (type == TWPT_BW ? 1 : 8));
    CHECK(info.Compression == TWCP_NONE);
    CHECK(fabs(unfix(info.XResolution) - wantedDpi) < 0.5);
    CHECK(unknownLength ? info.ImageLength == -1 : info.ImageLength > 0);
    printf("image info: %d x %d, %d bits\n", (int)info.ImageWidth, (int)info.ImageLength, info.BitsPerPixel);

    Image image = { 0 };
    uint32_t sum = 0;
    if (!native) {
        if (memoryTransfer(type, &info, &image)) {
            if (!unknownLength) {
                CHECK(image.height == info.ImageLength);
            }
            checkGeometry(image.width, image.height);
            checkFill(&image);
            sum = checksum(&image);
            free(reference.pixels);
            reference = image;
            image.pixels = NULL;
        }
    } else {
#ifndef __LP64__
        PicHandle picture = NULL;
        double start = CFAbsoluteTimeGetCurrent();
        TW_UINT16 result = call(DG_IMAGE, DAT_IMAGENATIVEXFER, MSG_GET, &picture);
        printf("native transfer: %.2f s\n", CFAbsoluteTimeGetCurrent() - start);
        CHECK(result == TWRC_XFERDONE);
        CHECK(picture != NULL);
        if (result == TWRC_XFERDONE && picture) {
            CHECK_SEQERROR(DG_IMAGE, DAT_IMAGENATIVEXFER, MSG_GET, &picture);
            int height = unknownLength ? reference.height : info.ImageLength;
            drawPicture(picture, bits, info.ImageWidth, height, &image);
            checkGeometry(image.width, image.height);
            if (image.pixels) {
                checkFill(&image);
                sum = checksum(&image);
                if (reference.pixels && reference.width == image.width && reference.height == image.height) {
                    long differing = 0;
                    for (int y = 0; y < image.height; y++) {
                        for (int x = 0; x < image.width; x++) {
                            for (int c = 0; c < (bits == 24 ? 3 : 1); c++) {
                                if (sample(&image, x, y, c) != sample(&reference, x, y, c)) {
                                    if (differing++ < 4) {
                                        printf("differs at %d,%d channel %d: picture %d, memory %d\n", x, y, c,
                                            sample(&image, x, y, c), sample(&reference, x, y, c));
                                    }
                                }
                            }
                        }
                    }
                    if (differing) {
                        printf("%ld samples differ\n", differing);
                    }
                }
            }
            KillPicture(picture);
        }
#endif
    }
    printf("pixels: %d x %d, checksum %08x\n", image.width, image.height, sum);
    free(image.pixels);

    CHECK(call(DG_CONTROL, DAT_PENDINGXFERS, MSG_ENDXFER, &pending) == TWRC_SUCCESS);
    CHECK(pending.Count == 0);
    CHECK_SEQERROR(DG_CONTROL, DAT_PENDINGXFERS, MSG_ENDXFER, &pending);
    CHECK_SEQERROR(DG_IMAGE, DAT_IMAGEINFO, MSG_GET, &info);
    disable();
    CHECK_SEQERROR(DG_CONTROL, DAT_USERINTERFACE, MSG_DISABLEDS, &interface);
    return sum;
}

static void resetPending(void)
{
    printf("-- pending transfers reset\n");
    if (!enable(1, 0)) {
        return;
    }
    TW_PENDINGXFERS pending = { 0 };
    CHECK(call(DG_CONTROL, DAT_PENDINGXFERS, MSG_RESET, &pending) == TWRC_SUCCESS);
    CHECK(pending.Count == 0);
    TW_IMAGEINFO info;
    CHECK_SEQERROR(DG_IMAGE, DAT_IMAGEINFO, MSG_GET, &info);
    disable();
}

static void checkClosedState(void)
{
    TW_IMAGEINFO info;
    TW_PENDINGXFERS pending = { 0 };
    TW_IMAGEMEMXFER transfer;
    TW_USERINTERFACE interface = { 0, 0, NULL };
    TW_EVENT event = { NULL, 0 };
    memset(&transfer, 0, sizeof(transfer));
    CHECK_SEQERROR(DG_IMAGE, DAT_IMAGEINFO, MSG_GET, &info);
    CHECK_SEQERROR(DG_IMAGE, DAT_IMAGEMEMXFER, MSG_GET, &transfer);
#ifndef __LP64__
    PicHandle picture = NULL;
    CHECK_SEQERROR(DG_IMAGE, DAT_IMAGENATIVEXFER, MSG_GET, &picture);
#endif
    CHECK_SEQERROR(DG_CONTROL, DAT_PENDINGXFERS, MSG_ENDXFER, &pending);
    CHECK_SEQERROR(DG_CONTROL, DAT_PENDINGXFERS, MSG_RESET, &pending);
    CHECK_SEQERROR(DG_CONTROL, DAT_USERINTERFACE, MSG_DISABLEDS, &interface);
    CHECK_SEQERROR(DG_CONTROL, DAT_EVENT, MSG_PROCESSEVENT, &event);
}

static void setLayout(void)
{
    TW_IMAGELAYOUT layout;
    memset(&layout, 0, sizeof(layout));
    layout.Frame.Left = fix(0);
    layout.Frame.Top = fix(0);
    layout.Frame.Right = fix(frameWidth);
    layout.Frame.Bottom = fix(frameHeight);
    CHECK(call(DG_IMAGE, DAT_IMAGELAYOUT, MSG_SET, &layout) == TWRC_SUCCESS);
    TW_IMAGELAYOUT now;
    CHECK(call(DG_IMAGE, DAT_IMAGELAYOUT, MSG_GET, &now) == TWRC_SUCCESS);
    CHECK(fabs(unfix(now.Frame.Right) - frameWidth) < 0.001);
    CHECK(fabs(unfix(now.Frame.Bottom) - frameHeight) < 0.001);
    layout.Frame.Right = fix(0);
    CHECK(call(DG_IMAGE, DAT_IMAGELAYOUT, MSG_SET, &layout) == TWRC_FAILURE);
    CHECK(condition() == TWCC_BADVALUE);
}

int main(int argc, char **argv)
{
    const char *device = NULL, *types = "012";
    int ui = 0;
    setvbuf(stdout, NULL, _IONBF, 0);
    int guard = sane_test_config_guard(&argc, argv);
    if (!guard) {
        guard = sane_test_device_guard();
    }
    if (guard) {
        return guard;
    }
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-d") && i + 1 < argc) {
            device = argv[++i];
        } else if (!strcmp(argv[i], "-t") && i + 1 < argc) {
            types = argv[++i];
        } else if (!strcmp(argv[i], "-r") && i + 1 < argc) {
            wantedDpi = atof(argv[++i]);
        } else if (!strcmp(argv[i], "-f") && i + 2 < argc) {
            frameWidth = atof(argv[++i]);
            frameHeight = atof(argv[++i]);
        } else if (!strcmp(argv[i], "-x") && i + 1 < argc) {
            fill = argv[++i];
        } else if (!strcmp(argv[i], "-l")) {
            unknownLength = 1;
        } else if (!strcmp(argv[i], "-u")) {
            ui = 1;
        } else {
            fprintf(stderr, "usage: %s [-d device] [-t types] [-r dpi] [-f w h] [-x white|black] [-l] [-u]\n", argv[0]);
            return 2;
        }
    }
    CFStringRef domain = CFSTR("org.darlinghq.twain.sane");
    if (device) {
        CFStringRef name = CFStringCreateWithCString(NULL, device, kCFStringEncodingUTF8);
        CFPreferencesSetAppValue(CFSTR("Device"), name, domain);
        CFPreferencesAppSynchronize(domain);
        CFRelease(name);
    }

    app.ProtocolMajor = TWON_PROTOCOLMAJOR;
    app.ProtocolMinor = TWON_PROTOCOLMINOR;
    app.SupportedGroups = DG_CONTROL | DG_IMAGE;
    memcpy(app.ProductName, "\011twain_scan", 10);
    CHECK(DSM_Entry(&app, NULL, DG_CONTROL, DAT_PARENT, MSG_OPENDSM, NULL) == TWRC_SUCCESS);
    if (DSM_Entry(&app, NULL, DG_CONTROL, DAT_IDENTITY, MSG_GETFIRST, (TW_MEMREF)&ds) != TWRC_SUCCESS) {
        printf("no data source\n");
        return 1;
    }
    printf("source: %.*s\n", ds.ProductName[0], ds.ProductName + 1);
    if (DSM_Entry(&app, NULL, DG_CONTROL, DAT_IDENTITY, MSG_OPENDS, (TW_MEMREF)&ds) != TWRC_SUCCESS) {
        TW_STATUS status = { 0, 0 };
        DSM_Entry(&app, NULL, DG_CONTROL, DAT_STATUS, MSG_GET, (TW_MEMREF)&status);
        printf("cannot open the source, condition %u\n", status.ConditionCode);
        return 1;
    }
    TW_CALLBACK registration = { (TW_MEMREF)callback, NULL, 0 };
    CHECK(call(DG_CONTROL, DAT_CALLBACK, MSG_REGISTER_CALLBACK, &registration) == TWRC_SUCCESS);
    TW_UINT32 group = 0;
    CHECK(call(DG_CONTROL, DAT_XFERGROUP, MSG_GET, &group) == TWRC_SUCCESS && group == DG_IMAGE);

    if (ui) {
        CHECK(setCapability(ICAP_XFERMECH, TWTY_UINT16, TWSX_MEMORY) == TWRC_SUCCESS);
        if (enable(1, 1)) {
            if (notice == MSG_XFERREADY) {
                TW_IMAGEINFO info;
                CHECK(call(DG_IMAGE, DAT_IMAGEINFO, MSG_GET, &info) == TWRC_SUCCESS);
                printf("image info: %d x %d, %d bits, %.0f dpi\n", (int)info.ImageWidth, (int)info.ImageLength,
                    info.BitsPerPixel, unfix(info.XResolution));
                Image image = { 0 };
                if (memoryTransfer(info.PixelType, &info, &image)) {
                    printf("pixels: %d x %d, checksum %08x\n", image.width, image.height, checksum(&image));
                }
                free(image.pixels);
                TW_PENDINGXFERS pending = { 0 };
                CHECK(call(DG_CONTROL, DAT_PENDINGXFERS, MSG_ENDXFER, &pending) == TWRC_SUCCESS);
            } else {
                printf("dialog cancelled\n");
                CHECK(notice == MSG_CLOSEDSREQ);
            }
            disable();
        }
    } else {
        checkClosedState();
        checkCapabilities();
        for (const char *t = types; *t; t++) {
            int type = *t - '0';
            if (!offersPixelType(type)) {
                printf("-- type %d: not offered by this device\n", type);
                continue;
            }
            CHECK(setCapability(ICAP_PIXELTYPE, TWTY_UINT16, type) == TWRC_SUCCESS);
            CHECK(getCurrent(ICAP_PIXELTYPE) == type);
            CHECK(getCurrent(ICAP_BITDEPTH) == (type == TWPT_BW ? 1 : type == TWPT_GRAY ? 8 : 24));
            TW_UINT16 result = setCapability(ICAP_XRESOLUTION, TWTY_FIX32, wantedDpi);
            CHECK(result == TWRC_SUCCESS);
            CHECK(fabs(getCurrent(ICAP_XRESOLUTION) - wantedDpi) < 0.01);
            CHECK(fabs(getCurrent(ICAP_YRESOLUTION) - wantedDpi) < 0.01);
            setLayout();
            uint32_t memory = scan(type, 0, 1);
            scan(type, 0, 0);
#ifndef __LP64__
            uint32_t native = scan(type, 1, 1);
            if (fill) {
                CHECK(native == memory);
            }
            printf("memory %08x, native %08x: %s\n", memory, native, memory == native ? "same" : "differ");
#else
            (void)memory;
#endif
        }
        resetPending();
    }

    CHECK(DSM_Entry(&app, NULL, DG_CONTROL, DAT_IDENTITY, MSG_CLOSEDS, (TW_MEMREF)&ds) == TWRC_SUCCESS);
    CHECK(DSM_Entry(&app, NULL, DG_CONTROL, DAT_PARENT, MSG_CLOSEDSM, NULL) == TWRC_SUCCESS);
    if (device) {
        CFPreferencesSetAppValue(CFSTR("Device"), NULL, domain);
        CFPreferencesAppSynchronize(domain);
    }
    printf("%s\n", failures ? "FAILED" : "PASSED");
    return failures != 0;
}
