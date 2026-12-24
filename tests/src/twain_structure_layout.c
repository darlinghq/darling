// Guest test (i386 and x86_64): the sizes and member offsets of the TWAIN structures are those of the public header of
// the macOS TWAIN.framework (natural alignment; TW_IDENTITY's Id is pointer sized).
//
// Build: clang -arch i386 -arch x86_64 twain_structure_layout.c -framework TWAIN -framework CoreServices
#include <TWAIN/TWAIN.h>
#include <stddef.h>
#include <stdio.h>

static int failures;

#define CHECK(expr, i386, x86_64)                                                       \
    do {                                                                                \
        size_t got = (expr), want = sizeof(void *) == 4 ? (i386) : (x86_64);            \
        if (got != want) {                                                              \
            printf("FAIL: %s is %zu, not %zu\n", #expr, got, want);                     \
            failures++;                                                                 \
        }                                                                               \
    } while (0)

int main(void)
{
    CHECK(sizeof(TW_FIX32), 4, 4);
    CHECK(offsetof(TW_FIX32, Whole), 0, 0);
    CHECK(offsetof(TW_FIX32, Frac), 2, 2);
    CHECK(sizeof(TW_FRAME), 16, 16);
    CHECK(offsetof(TW_FRAME, Left), 0, 0);
    CHECK(offsetof(TW_FRAME, Top), 4, 4);
    CHECK(offsetof(TW_FRAME, Right), 8, 8);
    CHECK(offsetof(TW_FRAME, Bottom), 12, 12);
    CHECK(sizeof(TW_MEMORY), 12, 16);
    CHECK(offsetof(TW_MEMORY, Flags), 0, 0);
    CHECK(offsetof(TW_MEMORY, Length), 4, 4);
    CHECK(offsetof(TW_MEMORY, TheMem), 8, 8);
    CHECK(sizeof(TW_VERSION), 42, 42);
    CHECK(offsetof(TW_VERSION, MajorNum), 0, 0);
    CHECK(offsetof(TW_VERSION, MinorNum), 2, 2);
    CHECK(offsetof(TW_VERSION, Language), 4, 4);
    CHECK(offsetof(TW_VERSION, Country), 6, 6);
    CHECK(offsetof(TW_VERSION, Info), 8, 8);
    CHECK(sizeof(TW_IDENTITY), 160, 168);
    CHECK(offsetof(TW_IDENTITY, Id), 0, 0);
    CHECK(offsetof(TW_IDENTITY, Version), 4, 8);
    CHECK(offsetof(TW_IDENTITY, ProtocolMajor), 46, 50);
    CHECK(offsetof(TW_IDENTITY, ProtocolMinor), 48, 52);
    CHECK(offsetof(TW_IDENTITY, SupportedGroups), 52, 56);
    CHECK(offsetof(TW_IDENTITY, Manufacturer), 56, 60);
    CHECK(offsetof(TW_IDENTITY, ProductFamily), 90, 94);
    CHECK(offsetof(TW_IDENTITY, ProductName), 124, 128);
    CHECK(sizeof(TW_CAPABILITY), 8, 16);
    CHECK(offsetof(TW_CAPABILITY, Cap), 0, 0);
    CHECK(offsetof(TW_CAPABILITY, ConType), 2, 2);
    CHECK(offsetof(TW_CAPABILITY, hContainer), 4, 8);
    CHECK(sizeof(TW_ARRAY), 12, 12);
    CHECK(offsetof(TW_ARRAY, ItemType), 0, 0);
    CHECK(offsetof(TW_ARRAY, NumItems), 4, 4);
    CHECK(offsetof(TW_ARRAY, ItemList), 8, 8);
    CHECK(sizeof(TW_ENUMERATION), 20, 20);
    CHECK(offsetof(TW_ENUMERATION, ItemType), 0, 0);
    CHECK(offsetof(TW_ENUMERATION, NumItems), 4, 4);
    CHECK(offsetof(TW_ENUMERATION, CurrentIndex), 8, 8);
    CHECK(offsetof(TW_ENUMERATION, DefaultIndex), 12, 12);
    CHECK(offsetof(TW_ENUMERATION, ItemList), 16, 16);
    CHECK(sizeof(TW_ONEVALUE), 8, 8);
    CHECK(offsetof(TW_ONEVALUE, ItemType), 0, 0);
    CHECK(offsetof(TW_ONEVALUE, Item), 4, 4);
    CHECK(sizeof(TW_RANGE), 24, 24);
    CHECK(offsetof(TW_RANGE, ItemType), 0, 0);
    CHECK(offsetof(TW_RANGE, MinValue), 4, 4);
    CHECK(offsetof(TW_RANGE, MaxValue), 8, 8);
    CHECK(offsetof(TW_RANGE, StepSize), 12, 12);
    CHECK(offsetof(TW_RANGE, DefaultValue), 16, 16);
    CHECK(offsetof(TW_RANGE, CurrentValue), 20, 20);
    CHECK(sizeof(TW_EVENT), 8, 16);
    CHECK(offsetof(TW_EVENT, pEvent), 0, 0);
    CHECK(offsetof(TW_EVENT, TWMessage), 4, 8);
    CHECK(sizeof(TW_IMAGEINFO), 44, 44);
    CHECK(offsetof(TW_IMAGEINFO, XResolution), 0, 0);
    CHECK(offsetof(TW_IMAGEINFO, YResolution), 4, 4);
    CHECK(offsetof(TW_IMAGEINFO, ImageWidth), 8, 8);
    CHECK(offsetof(TW_IMAGEINFO, ImageLength), 12, 12);
    CHECK(offsetof(TW_IMAGEINFO, SamplesPerPixel), 16, 16);
    CHECK(offsetof(TW_IMAGEINFO, BitsPerSample), 18, 18);
    CHECK(offsetof(TW_IMAGEINFO, BitsPerPixel), 34, 34);
    CHECK(offsetof(TW_IMAGEINFO, Planar), 36, 36);
    CHECK(offsetof(TW_IMAGEINFO, PixelType), 38, 38);
    CHECK(offsetof(TW_IMAGEINFO, Compression), 40, 40);
    CHECK(sizeof(TW_IMAGELAYOUT), 28, 28);
    CHECK(offsetof(TW_IMAGELAYOUT, Frame), 0, 0);
    CHECK(offsetof(TW_IMAGELAYOUT, DocumentNumber), 16, 16);
    CHECK(offsetof(TW_IMAGELAYOUT, PageNumber), 20, 20);
    CHECK(offsetof(TW_IMAGELAYOUT, FrameNumber), 24, 24);
    CHECK(sizeof(TW_IMAGEMEMXFER), 40, 48);
    CHECK(offsetof(TW_IMAGEMEMXFER, Compression), 0, 0);
    CHECK(offsetof(TW_IMAGEMEMXFER, BytesPerRow), 4, 4);
    CHECK(offsetof(TW_IMAGEMEMXFER, Columns), 8, 8);
    CHECK(offsetof(TW_IMAGEMEMXFER, Rows), 12, 12);
    CHECK(offsetof(TW_IMAGEMEMXFER, XOffset), 16, 16);
    CHECK(offsetof(TW_IMAGEMEMXFER, YOffset), 20, 20);
    CHECK(offsetof(TW_IMAGEMEMXFER, BytesWritten), 24, 24);
    CHECK(offsetof(TW_IMAGEMEMXFER, Memory), 28, 32);
    CHECK(sizeof(TW_PENDINGXFERS), 8, 8);
    CHECK(offsetof(TW_PENDINGXFERS, Count), 0, 0);
    CHECK(sizeof(TW_SETUPMEMXFER), 12, 12);
    CHECK(offsetof(TW_SETUPMEMXFER, MinBufSize), 0, 0);
    CHECK(offsetof(TW_SETUPMEMXFER, MaxBufSize), 4, 4);
    CHECK(offsetof(TW_SETUPMEMXFER, Preferred), 8, 8);
    CHECK(sizeof(TW_STATUS), 4, 4);
    CHECK(offsetof(TW_STATUS, ConditionCode), 0, 0);
    CHECK(sizeof(TW_USERINTERFACE), 8, 16);
    CHECK(offsetof(TW_USERINTERFACE, ShowUI), 0, 0);
    CHECK(offsetof(TW_USERINTERFACE, ModalUI), 2, 2);
    CHECK(offsetof(TW_USERINTERFACE, hParent), 4, 8);
    CHECK(sizeof(TW_CALLBACK), 12, 24);
    CHECK(offsetof(TW_CALLBACK, CallBackProc), 0, 0);
    CHECK(offsetof(TW_CALLBACK, RefCon), 4, 8);
    CHECK(offsetof(TW_CALLBACK, Message), 8, 16);
    CHECK(offsetof(TW_PENDINGXFERS, EOJ), 4, 4);
    printf("%s\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
