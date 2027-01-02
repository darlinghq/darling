// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests for vImage's conversions between 10-bit RGB and ARGB pixels. The expected values come from guest probe G-XM60
// (Apple's library on arm64): inputs are regenerated with the probe's generators and the outputs compared by its FNV
// hashes. Where this differs from Apple on purpose, the expected value is this implementation's and marked so.
// Marker: vimage_10bit_c41e.
#include <Accelerate/Accelerate.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
// the generators round as the probe's did
#pragma STDC FP_CONTRACT OFF

static int g_failures;
static const char *g_name = "";

#define CHECK(cond) do { if (!(cond)) { \
        if (g_failures++ < 100) printf("FAIL %s line %d: %s\n", g_name, __LINE__, #cond); } } while (0)

enum { T8, TQ12, T16U, TF, TH };
enum { RGBA, XRGB, ARGB };

static const size_t ELEMENT[] = { 1, 2, 2, 4, 2 };

typedef struct {
    int32_t lo, hi, outMin, outMax;
    const uint8_t *map;
    vImage_Flags flags;
    uint32_t alpha;     // XRGB2101010 sources; the bits of the float for FFFF and 16F
} Args;

typedef vImage_Error (*call_t)(const vImage_Buffer *, const vImage_Buffer *, const Args *);

static float float_of(uint32_t bits) {
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static uint32_t bits_of(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

#define TO_ARGB(n) static vImage_Error call_##n(const vImage_Buffer *s, const vImage_Buffer *d, const Args *a) { \
        return vImageConvert_##n(s, d, a->lo, a->hi, a->map, a->flags); }
#define XRGB_TO_ARGB(n, value) static vImage_Error call_##n(const vImage_Buffer *s, const vImage_Buffer *d, \
                                                           const Args *a) { \
        return vImageConvert_##n(s, value, d, a->lo, a->hi, a->map, a->flags); }
#define FROM_ARGB(n) TO_ARGB(n)
#define FROM_Q12(n) static vImage_Error call_##n(const vImage_Buffer *s, const vImage_Buffer *d, const Args *a) { \
        return vImageConvert_##n(s, d, a->lo, a->hi, a->outMin, a->outMax, a->map, a->flags); }

TO_ARGB(RGBA1010102ToARGB8888)
TO_ARGB(RGBA1010102ToARGB16Q12)
TO_ARGB(RGBA1010102ToARGB16U)
TO_ARGB(ARGB2101010ToARGB8888)
TO_ARGB(ARGB2101010ToARGB16Q12)
TO_ARGB(ARGB2101010ToARGB16U)
TO_ARGB(ARGB2101010ToARGBFFFF)
TO_ARGB(ARGB2101010ToARGB16F)
XRGB_TO_ARGB(XRGB2101010ToARGB8888, (Pixel_8)a->alpha)
XRGB_TO_ARGB(XRGB2101010ToARGB16Q12, (int16_t)a->alpha)
XRGB_TO_ARGB(XRGB2101010ToARGB16U, (uint16_t)a->alpha)
XRGB_TO_ARGB(XRGB2101010ToARGBFFFF, float_of(a->alpha))
XRGB_TO_ARGB(XRGB2101010ToARGB16F, float_of(a->alpha))
FROM_ARGB(ARGB8888ToRGBA1010102)
FROM_ARGB(ARGB8888ToXRGB2101010)
FROM_ARGB(ARGB8888ToARGB2101010)
FROM_ARGB(ARGB16UToRGBA1010102)
FROM_ARGB(ARGB16UToXRGB2101010)
FROM_ARGB(ARGB16UToARGB2101010)
FROM_ARGB(ARGBFFFFToXRGB2101010)
FROM_ARGB(ARGBFFFFToARGB2101010)
FROM_Q12(ARGB16Q12ToRGBA1010102)
FROM_Q12(ARGB16Q12ToXRGB2101010)
FROM_Q12(ARGB16Q12ToARGB2101010)

#define RANGES 14
static const int32_t RANGE[RANGES][4] = {
    { 0, 1023, 0, 1023 }, { 64, 940, 0, 1023 }, { 384, 895, 0, 1023 }, { 0, 255, 0, 255 }, { 100, 103, 90, 200 },
    { 64, 940, 64, 940 }, { 500, 500, 0, 1023 }, { 940, 64, 0, 1023 }, { -100, 1200, 0, 1023 }, { -1, 1023, 0, 1023 },
    { 0, 1024, 0, 1023 }, { 0, 1023, 800, 200 }, { 0, 1023, -5, 5000 }, { -70000, 70000, -70000, 70000 } };

typedef struct {
    const char *name;
    call_t call;
    int packed, type, toARGB;
    // One hash per range, over the four channel hashes of the probe; 0 where the range is invalid. With
    // kvImageDoNotClamp in noClamp, for the float types.
    uint64_t data[RANGES], noClamp[RANGES];
    // The probe's padded, dst-smaller and src-larger cases.
    uint64_t geom[3];
} Function;

// Ranges (indexes into RANGE) whose hash is this implementation's, because the result differs from Apple's
// (see vImage10Bit.c); all others are the probe's.
// 1 2 4 5: ARGBFFFFToXRGB2101010 ARGBFFFFToARGB2101010
// 1 2 4 5 with kvImageDoNotClamp: ARGBFFFFToXRGB2101010 ARGBFFFFToARGB2101010
// 1 4 5: ARGB2101010ToARGB16Q12
// 4: XRGB2101010ToARGB16Q12
// 4 13: RGBA1010102ToARGB16Q12
// 12 13: ARGB16Q12ToXRGB2101010 ARGB16Q12ToARGB2101010
// 13: ARGB16Q12ToRGBA1010102
static const Function FUNCTIONS[] = {
    { "RGBA1010102ToARGB8888", call_RGBA1010102ToARGB8888, RGBA, T8, 1,
      { 0xb481430c92338f5bULL, 0xc453cc7452aabc06ULL, 0x25efccecbbb46ef3ULL, 0x4f66ce0dda18b4d1ULL,
       0x54042d114b379efbULL, 0xc453cc7452aabc06ULL, 0, 0, 0xb481430c92338f5bULL, 0xb481430c92338f5bULL,
       0xb481430c92338f5bULL, 0xb481430c92338f5bULL, 0xb481430c92338f5bULL, 0xb481430c92338f5bULL },
      { 0 },
      { 0x3658774bb78a22f2ULL, 0x8c632c80ba145a04ULL, 0x2d36226da29b0a82ULL } },
    { "ARGB8888ToRGBA1010102", call_ARGB8888ToRGBA1010102, RGBA, T8, 0,
      { 0x8ed8346cf74a7babULL, 0x2e7b53ebdf3eb28aULL, 0xa4af061841244975ULL, 0xae8be7facfe41502ULL,
       0xc02b214457d90b1fULL, 0x2e7b53ebdf3eb28aULL, 0, 0, 0x8ed8346cf74a7babULL, 0x8ed8346cf74a7babULL,
       0x8ed8346cf74a7babULL, 0x8ed8346cf74a7babULL, 0x8ed8346cf74a7babULL, 0x8ed8346cf74a7babULL },
      { 0 },
      { 0x49a4ece1b1c1805dULL, 0x233c8eef1ae6a9a7ULL, 0x968f49f5326b49d5ULL } },
    { "RGBA1010102ToARGB16Q12", call_RGBA1010102ToARGB16Q12, RGBA, TQ12, 1,
      { 0x81396a912cf88e0aULL, 0x37474f71e65eb332ULL, 0xb72eadf207e9563dULL, 0xec9e9269330d4e79ULL,
       0x57e0c2d47c6fc400ULL, 0x37474f71e65eb332ULL, 0, 0, 0x41767cec34fc1fe8ULL, 0xa54e76029c54b669ULL,
       0xb70b593880a00c63ULL, 0x81396a912cf88e0aULL, 0x81396a912cf88e0aULL, 0xb86e1a3c7dcc0dc2ULL },
      { 0 },
      { 0x33689f1d20c65d8bULL, 0x24f892354400d2aaULL, 0x6feae27c9e3358bdULL } },
    { "ARGB16Q12ToRGBA1010102", call_ARGB16Q12ToRGBA1010102, RGBA, TQ12, 0,
      { 0x9611d51cfd2c83a0ULL, 0xd5d891c38127b7c4ULL, 0x8866a07edec3818bULL, 0x02aed13c30495f35ULL,
       0xf9fd32031bbf8e22ULL, 0xe5de2f951e10f7aaULL, 0, 0, 0xbaf497a17c6162edULL, 0x5134b04248b2ebabULL,
       0x7b9efc7f404345e5ULL, 0, 0x9611d51cfd2c83a0ULL, 0x5632fccbfb59d715ULL },
      { 0 },
      { 0x66ed30c908aa40d7ULL, 0x6df10cd20e682c39ULL, 0xdc45c646d97f0d06ULL } },
    { "RGBA1010102ToARGB16U", call_RGBA1010102ToARGB16U, RGBA, T16U, 1,
      { 0x009e2b7d1cb6fae8ULL, 0x70a55ba4fa49ab28ULL, 0xc9c0e3a74c1057eeULL, 0x134a2cccf6e6f9d3ULL,
       0xb7d0e9a5c6a78655ULL, 0x70a55ba4fa49ab28ULL, 0, 0, 0, 0, 0, 0x009e2b7d1cb6fae8ULL, 0x009e2b7d1cb6fae8ULL, 0 },
      { 0 },
      { 0x529a2962cd52f963ULL, 0xbf1bbe5d05a6c2faULL, 0xb03cce3ed647365dULL } },
    { "ARGB16UToRGBA1010102", call_ARGB16UToRGBA1010102, RGBA, T16U, 0,
      { 0xb607c49b31e93ebcULL, 0x3f556f84dd0a5c63ULL, 0x0016405220f4f7c4ULL, 0x59189ab44767cfffULL,
       0xc7e15601c8bc4815ULL, 0x3f556f84dd0a5c63ULL, 0, 0, 0, 0, 0, 0xb607c49b31e93ebcULL, 0xb607c49b31e93ebcULL, 0 },
      { 0 },
      { 0x555c8dbf2da528beULL, 0xbdb1ded1425250b1ULL, 0xf3ad77d037b2d381ULL } },
    { "XRGB2101010ToARGB8888", call_XRGB2101010ToARGB8888, XRGB, T8, 1,
      { 0x33006d92eb16c83cULL, 0x3a32064d3ece5f32ULL, 0x1e7ded4953950bceULL, 0x0f19fe2e021bbdc8ULL,
       0x0e9bf2b03db1ed4aULL, 0x3a32064d3ece5f32ULL, 0, 0, 0, 0, 0, 0x33006d92eb16c83cULL, 0x33006d92eb16c83cULL, 0 },
      { 0 },
      { 0x51dc4ea63085f5a9ULL, 0x3bae5ef650fd10edULL, 0x785db75b548cc2feULL } },
    { "ARGB8888ToXRGB2101010", call_ARGB8888ToXRGB2101010, XRGB, T8, 0,
      { 0x9aa5302791d772bfULL, 0x05d569487dab2d06ULL, 0x6dbae14be6b48d21ULL, 0x1c09f3a5cdc3fdf6ULL,
       0xf9989fb17f1c90fbULL, 0x05d569487dab2d06ULL, 0, 0, 0, 0, 0, 0x9aa5302791d772bfULL, 0x9aa5302791d772bfULL, 0 },
      { 0 },
      { 0x32e574493b7cb135ULL, 0xbb16beb7298b34cfULL, 0x117c30f8d75fe779ULL } },
    { "XRGB2101010ToARGB16Q12", call_XRGB2101010ToARGB16Q12, XRGB, TQ12, 1,
      { 0xa46d0797a49c819cULL, 0xace817cdd2a84cc5ULL, 0x7b9e66cac864073fULL, 0x79f2ad354973e7a2ULL,
       0x4eb400402826cce0ULL, 0xace817cdd2a84cc5ULL, 0, 0, 0, 0, 0, 0xa46d0797a49c819cULL, 0xa46d0797a49c819cULL, 0 },
      { 0 },
      { 0x5449589ba244aa49ULL, 0x7bac68baab6fb370ULL, 0xcc36eadf2dd311d6ULL } },
    { "ARGB16Q12ToXRGB2101010", call_ARGB16Q12ToXRGB2101010, XRGB, TQ12, 0,
      { 0x287ee33f0d6aeacbULL, 0x1a87a6a010839f4fULL, 0xf6a1549f2c6c3da8ULL, 0x0749b29dcec98806ULL,
       0xf2d72f96562c97f9ULL, 0x13a0acbe0bd6e0f1ULL, 0, 0, 0x37e36c95ffa2f5aaULL, 0x2fc6b64e08f4ee54ULL,
       0xce514125fe3a4112ULL, 0, 0x287ee33f0d6aeacbULL, 0xd307f9dae2fc92a2ULL },
      { 0 },
      { 0x48e70eb737b044d3ULL, 0xcc935c3cebfa605eULL, 0x2947cd966aa948e2ULL } },
    { "XRGB2101010ToARGB16U", call_XRGB2101010ToARGB16U, XRGB, T16U, 1,
      { 0xb908b832bcbbc8e5ULL, 0x48236b56d2714522ULL, 0xd5aab2cfb2a0e4feULL, 0x8f729bf0b157431cULL,
       0xaa44f2ea47b9cdcdULL, 0x48236b56d2714522ULL, 0, 0, 0, 0, 0, 0xb908b832bcbbc8e5ULL, 0xb908b832bcbbc8e5ULL, 0 },
      { 0 },
      { 0xe16530f1b0d148f4ULL, 0x48993d97189f5313ULL, 0x17d16a76ee09648cULL } },
    { "ARGB16UToXRGB2101010", call_ARGB16UToXRGB2101010, XRGB, T16U, 0,
      { 0xcde21958ce133b1cULL, 0xe78999333e355f43ULL, 0x06b2282e795db824ULL, 0x7dc88e7fe71410dfULL,
       0x53173f054af808f5ULL, 0xe78999333e355f43ULL, 0, 0, 0, 0, 0, 0xcde21958ce133b1cULL, 0xcde21958ce133b1cULL, 0 },
      { 0 },
      { 0xc7a5769102bfa3ecULL, 0x53323ec001ee9472ULL, 0xb6cc8f2cdde9df0bULL } },
    { "XRGB2101010ToARGBFFFF", call_XRGB2101010ToARGBFFFF, XRGB, TF, 1,
      { 0x693af04cf3e18855ULL, 0xdb1e9e0686670ee1ULL, 0xdb5ab7ac4df17099ULL, 0x77f0208e6a998c42ULL,
       0x673f3fd5f88e64f1ULL, 0xdb1e9e0686670ee1ULL, 0, 0, 0, 0, 0, 0x693af04cf3e18855ULL, 0x693af04cf3e18855ULL, 0 },
      { 0x693af04cf3e18855ULL, 0x24dea0c0a60da08dULL, 0x3561c79950ae9ccaULL, 0xd2cd63bccbc3f974ULL,
       0xcf28e313d8134944ULL, 0x24dea0c0a60da08dULL, 0, 0, 0, 0, 0, 0x693af04cf3e18855ULL, 0x693af04cf3e18855ULL, 0 },
      { 0x60e9d8d6d2084394ULL, 0x1c14256c7a026824ULL, 0xdf210d7c9a0b13a7ULL } },
    { "ARGBFFFFToXRGB2101010", call_ARGBFFFFToXRGB2101010, XRGB, TF, 0,
      { 0x450994f2e06aecfaULL, 0xb465ae26e1d95877ULL, 0x87f8b7fd37590980ULL, 0xea93da0db7da0d30ULL,
       0x6929067c641a0667ULL, 0xb465ae26e1d95877ULL, 0, 0, 0, 0, 0, 0x450994f2e06aecfaULL, 0x450994f2e06aecfaULL, 0 },
      { 0x450994f2e06aecfaULL, 0xa58aab028342e40eULL, 0xe8837d0848031d70ULL, 0x28d108ac06038c3eULL,
       0x16fa6ffeaca2b914ULL, 0xa58aab028342e40eULL, 0, 0, 0, 0, 0, 0x450994f2e06aecfaULL, 0x450994f2e06aecfaULL, 0 },
      { 0x7d1c9ffac450266fULL, 0x44d6f7e97ae229e6ULL, 0x1c42ac6bbdf03b0bULL } },
    { "XRGB2101010ToARGB16F", call_XRGB2101010ToARGB16F, XRGB, TH, 1,
      { 0x90392adbe12cdab9ULL, 0xe9ce20e375443be0ULL, 0x7602c75392469319ULL, 0x9802dec97f30d2ffULL,
       0xe3b39806fb437a7dULL, 0xe9ce20e375443be0ULL, 0, 0, 0, 0, 0, 0x90392adbe12cdab9ULL, 0x90392adbe12cdab9ULL, 0 },
      { 0x90392adbe12cdab9ULL, 0xb72dad0965af843fULL, 0xb9a3699fb41b132eULL, 0x7ab3b21afaed57c9ULL,
       0x818f01655714ce39ULL, 0xb72dad0965af843fULL, 0, 0, 0, 0, 0, 0x90392adbe12cdab9ULL, 0x90392adbe12cdab9ULL, 0 },
      { 0x44763e825dd2810bULL, 0x638444150ece8137ULL, 0xdb8cd5ae1fee8c64ULL } },
    { "ARGB2101010ToARGB8888", call_ARGB2101010ToARGB8888, ARGB, T8, 1,
      { 0x271b6ac2d4244b58ULL, 0xd80ed95a394c6c36ULL, 0xf3dd00b41ab5733aULL, 0x7568a18466ee634cULL,
       0xe400721bdd0b43b6ULL, 0xd80ed95a394c6c36ULL, 0, 0, 0, 0, 0, 0x271b6ac2d4244b58ULL, 0x271b6ac2d4244b58ULL, 0 },
      { 0 },
      { 0x825c8b69985d7d37ULL, 0x786ce1a50f870d02ULL, 0xbdaf7abb603b5478ULL } },
    { "ARGB8888ToARGB2101010", call_ARGB8888ToARGB2101010, ARGB, T8, 0,
      { 0x8ed8346cf74a7babULL, 0x2e7b53ebdf3eb28aULL, 0xa4af061841244975ULL, 0xae8be7facfe41502ULL,
       0xc02b214457d90b1fULL, 0x2e7b53ebdf3eb28aULL, 0, 0, 0, 0, 0, 0x8ed8346cf74a7babULL, 0x8ed8346cf74a7babULL, 0 },
      { 0 },
      { 0x0e8330177f140475ULL, 0x9c4aea63b0360d0fULL, 0x7e5808b369a40cb9ULL } },
    { "ARGB2101010ToARGB16Q12", call_ARGB2101010ToARGB16Q12, ARGB, TQ12, 1,
      { 0x7f0bd7bf52a108a2ULL, 0x2eb6f4ed5ea2b2fbULL, 0xf1c508e107d788a9ULL, 0x4815667d402e9340ULL,
       0x87bd674c0f0d8faaULL, 0x2eb6f4ed5ea2b2fbULL, 0, 0, 0, 0, 0, 0x7f0bd7bf52a108a2ULL, 0x7f0bd7bf52a108a2ULL, 0 },
      { 0 },
      { 0x5be7fc089b86fa43ULL, 0x0d198e39fc1045f3ULL, 0xa9412fe65ed72f7fULL } },
    { "ARGB16Q12ToARGB2101010", call_ARGB16Q12ToARGB2101010, ARGB, TQ12, 0,
      { 0x9611d51cfd2c83a0ULL, 0xd5d891c38127b7c4ULL, 0x8866a07edec3818bULL, 0x02aed13c30495f35ULL,
       0xf9fd32031bbf8e22ULL, 0xe5de2f951e10f7aaULL, 0, 0, 0xbaf497a17c6162edULL, 0x5134b04248b2ebabULL,
       0x7b9efc7f404345e5ULL, 0, 0x9611d51cfd2c83a0ULL, 0x5632fccbfb59d715ULL },
      { 0 },
      { 0x1093247b8709b293ULL, 0x18056f9cce0a245eULL, 0xf6bdfc81c807e162ULL } },
    { "ARGB2101010ToARGB16U", call_ARGB2101010ToARGB16U, ARGB, T16U, 1,
      { 0xf6c28108a2198ffcULL, 0x6b8a6bbbde2a7043ULL, 0x9b0553e4b398debfULL, 0xddf7f42acb9344e9ULL,
       0x427150d01539801cULL, 0x6b8a6bbbde2a7043ULL, 0, 0, 0, 0, 0, 0xf6c28108a2198ffcULL, 0xf6c28108a2198ffcULL, 0 },
      { 0 },
      { 0x323ffcd947bad4acULL, 0x0f371ae4daa8f0b9ULL, 0x1baeb792036f25acULL } },
    { "ARGB16UToARGB2101010", call_ARGB16UToARGB2101010, ARGB, T16U, 0,
      { 0xb607c49b31e93ebcULL, 0x3f556f84dd0a5c63ULL, 0x0016405220f4f7c4ULL, 0x59189ab44767cfffULL,
       0xc7e15601c8bc4815ULL, 0x3f556f84dd0a5c63ULL, 0, 0, 0, 0, 0, 0xb607c49b31e93ebcULL, 0xb607c49b31e93ebcULL, 0 },
      { 0 },
      { 0x826fb6b88b0322acULL, 0x809ab30e5db5b3f2ULL, 0x2535f2c0ba02198bULL } },
    { "ARGB2101010ToARGBFFFF", call_ARGB2101010ToARGBFFFF, ARGB, TF, 1,
      { 0xf53e7312a79ede40ULL, 0x6b4b2cf5c7794578ULL, 0x19e93e1c7ddfa8d8ULL, 0xd3706059582b2a63ULL,
       0x70c010aae4c192c4ULL, 0x6b4b2cf5c7794578ULL, 0, 0, 0, 0, 0, 0xf53e7312a79ede40ULL, 0xf53e7312a79ede40ULL, 0 },
      { 0xf53e7312a79ede40ULL, 0x224bfcb95b07843cULL, 0xaab497c7233dccbbULL, 0x9473fa049106ef0dULL,
       0xb53e2f12eb66a8adULL, 0x224bfcb95b07843cULL, 0, 0, 0, 0, 0, 0xf53e7312a79ede40ULL, 0xf53e7312a79ede40ULL, 0 },
      { 0xbbc28a5d68486188ULL, 0xf03791539fbe986fULL, 0xa593ab1ebcc8fb11ULL } },
    { "ARGBFFFFToARGB2101010", call_ARGBFFFFToARGB2101010, ARGB, TF, 0,
      { 0xefe6858b720dbea9ULL, 0xd642e0e1ce237ffcULL, 0xdc98c00d2134d243ULL, 0x4772cad66e989bc3ULL,
       0xbca48373f740229cULL, 0xd642e0e1ce237ffcULL, 0, 0, 0, 0, 0, 0xefe6858b720dbea9ULL, 0xefe6858b720dbea9ULL, 0 },
      { 0xefe6858b720dbea9ULL, 0x4552c966d662edd1ULL, 0x1f79d0ab7e10e8e3ULL, 0x6ba01c4fada20039ULL,
       0x3eb00d012ef41c63ULL, 0x4552c966d662edd1ULL, 0, 0, 0, 0, 0, 0xefe6858b720dbea9ULL, 0xefe6858b720dbea9ULL, 0 },
      { 0x366541bdec2df26fULL, 0x5b419487204fad66ULL, 0x014f276362ca420bULL } },
    { "ARGB2101010ToARGB16F", call_ARGB2101010ToARGB16F, ARGB, TH, 1,
      { 0x6ea0e242d8ec0facULL, 0x29fca2f7b21b5f3dULL, 0x55a91448d05a7e60ULL, 0x03552d527db11572ULL,
       0x37da0136b2740258ULL, 0x29fca2f7b21b5f3dULL, 0, 0, 0, 0, 0, 0x6ea0e242d8ec0facULL, 0x6ea0e242d8ec0facULL, 0 },
      { 0x6ea0e242d8ec0facULL, 0x14980044210f2ddeULL, 0xad7306c9fa023bf7ULL, 0x8419172a74d184d8ULL,
       0xde082d51ca35b620ULL, 0x14980044210f2ddeULL, 0, 0, 0, 0, 0, 0x6ea0e242d8ec0facULL, 0x6ea0e242d8ec0facULL, 0 },
      { 0xd727e65d689e61a9ULL, 0x4786fdce52440f27ULL, 0xe54631d33e251c6eULL } },
};

#define COUNT (sizeof(FUNCTIONS) / sizeof(FUNCTIONS[0]))

// ---- the probe's generators and hash ----
static uint64_t g_state;

static void seed(uint64_t s) {
    g_state = 0x9e3779b97f4a7c15ULL ^ (s * 0x2545f4914f6cdd1dULL);
}

static uint32_t random32(void) {
    g_state ^= g_state << 13;
    g_state ^= g_state >> 7;
    g_state ^= g_state << 17;
    return (uint32_t)(g_state >> 16);
}

static uint64_t fnv(uint64_t h, uint64_t value, int bytes) {
    for (int i = 0; i < bytes; i++)
        h = (h ^ ((value >> (8 * i)) & 255)) * 1099511628211ULL;
    return h;
}

#define FNV_START 1469598103934665603ULL

// Every value of each 10-bit channel with the others at 0, 512 and 1023, then random words.
static void packed_image(uint8_t *out, size_t count, int packed) {
    static const uint32_t FIXED[] = { 0, 512, 1023 };
    seed(62);
    for (size_t n = 0; n < count; n++) {
        uint32_t word = random32();
        if (n < 9 * 1024) {
            uint32_t v[4] = { n & 3 };
            for (int c = 1; c < 4; c++)
                v[c] = n / 3072 == (size_t)c - 1 ? n & 1023 : FIXED[n / 1024 % 3];
            word = packed == RGBA ? __builtin_bswap32(v[1] << 22 | v[2] << 12 | v[3] << 2 | v[0])
                                  : v[0] << 30 | v[1] << 20 | v[2] << 10 | v[3];
        }
        memcpy(out + 4 * n, &word, 4);
    }
}

static const uint32_t SPECIAL[] = { 0, 0x80000000, 0x3f800000, 0xbf800000, 0x40000000, 0x7f800000, 0xff800000,
    0x7fc00000, 0x7f7fffff, 1, 0x3f7fffff, 0x3f800001, 0x3f000000, 0x3a802008, 0xba802008, 0x3eaaaaab };

static uint32_t channel_random(int type) {
    uint32_t x = random32();
    if (type == T8)
        return x & 255;
    if (type == T16U)
        return x & 65535;
    if (type == TQ12)
        return (x & 4 ? (x >> 8) % 4097 : (x >> 8) & 0xffff) & 0xffff;
    if ((x & 7) == 0)
        return SPECIAL[(x >> 8) & 15];
    return bits_of((float)((x >> 8) & 0xffffff) / 16777216.0f * 1.25f - 0.125f);
}

static uint32_t channel_ramp(int type, uint32_t i) {
    if (type == T8)
        return i;
    if (type == T16U)
        return i == 1023 ? 65535 : i * 64 + i % 64;
    if (type == TQ12)
        return i < 4097 ? i : ((i - 4097) * 64 + (i - 4097) % 64 - 32768) & 0xffff;
    if (i >= 2048)
        return SPECIAL[i - 2048];
    return bits_of(((float)(i / 2) + (i & 1 ? 0.5f : 0)) / 1023.0f);
}

#define ARGB_WIDTH 128
static const uint32_t RAMP_SIZE[] = { 256, 5121, 1024, 2064 };

static size_t argb_height(int type) {
    return (RAMP_SIZE[type] * 10 + 32768 + ARGB_WIDTH - 1) / ARGB_WIDTH;
}

static void argb_image(uint8_t *out, int type) {
    const uint32_t values = RAMP_SIZE[type], ramps = values * 10;
    const uint32_t top[] = { 255, 4096, 65535, 0x3f800000 }, middle[] = { 127, 2048, 32767, 0x3f000000 };
    seed(61);
    for (size_t n = 0; n < argb_height(type) * ARGB_WIDTH; n++) {
        uint32_t pixel[4] = { channel_random(type), 0, 0, 0 };
        if (n < ramps) {
            const uint32_t set = n / values, vary = set / 3, fixed = set % 3;
            const uint32_t v = channel_ramp(type, n % values), f = fixed == 0 ? 0 : fixed == 1 ? middle[type] : top[type];
            for (int c = 1; c < 4; c++)
                pixel[c] = set == 9 || vary == (uint32_t)c - 1 ? v : f;
            pixel[0] = v;
        } else {
            for (int c = 0; c < 4; c++)
                pixel[c] = channel_random(type);
        }
        for (int c = 0; c < 4; c++)
            memcpy(out + (n * 4 + c) * ELEMENT[type], &pixel[c], ELEMENT[type]);
    }
}

static size_t pixel_size(const Function *f, int source) {
    return source == f->toARGB ? 4 : 4 * ELEMENT[f->type];
}

static Args default_args(const Function *f) {
    static const uint32_t ALPHA[] = { 200, 3000, 40000, 0x3e800000, 0x3e800000 };
    Args a = { 0, 1023, 0, 1023, NULL, kvImageDoNotTile, ALPHA[f->type] };
    return a;
}

static uint32_t field_of(const uint8_t *pixel, int packed, int channel) {
    uint32_t word;
    memcpy(&word, pixel, 4);
    if (packed == RGBA) {
        word = __builtin_bswap32(word);
        return channel ? (word >> (32 - 10 * channel)) & 1023 : word & 3;
    }
    return channel ? (word >> (30 - 10 * channel)) & 1023 : word >> 30;
}

// Every range on the probe's image: each field value and each element value of the ramps, then random ones.
static void test_data(const Function *f) {
    const size_t width = f->toARGB ? 768 : ARGB_WIDTH, height = f->toARGB ? 128 : argb_height(f->type);
    const size_t count = width * height, in = pixel_size(f, 1), out = pixel_size(f, 0);
    uint8_t *src = malloc(count * in), *dst = malloc(count * out);
    if (f->toARGB)
        packed_image(src, count, f->packed);
    else
        argb_image(src, f->type);
    vImage_Buffer s = { src, height, width, width * in }, d = { dst, height, width, width * out };
    for (int noClamp = 0; noClamp < (f->type >= TF ? 2 : 1); noClamp++) {
        for (int r = 0; r < RANGES; r++) {
            Args a = default_args(f);
            a.lo = RANGE[r][0], a.hi = RANGE[r][1], a.outMin = RANGE[r][2], a.outMax = RANGE[r][3];
            if (noClamp)
                a.flags |= kvImageDoNotClamp;
            const uint64_t want = noClamp ? f->noClamp[r] : f->data[r];
            const vImage_Error error = f->call(&s, &d, &a);
            CHECK(error == (want ? kvImageNoError : kvImageInvalidParameter));
            if (error || !want)
                continue;
            uint64_t channel[4] = { FNV_START, FNV_START, FNV_START, FNV_START }, all = FNV_START;
            for (size_t n = 0; n < count; n++)
                for (int c = 0; c < 4; c++) {
                    uint32_t value = 0;
                    if (f->toARGB)
                        memcpy(&value, dst + (n * 4 + c) * ELEMENT[f->type], ELEMENT[f->type]);
                    else
                        value = field_of(dst + 4 * n, f->packed, c);
                    channel[c] = fnv(channel[c], value, 4);
                }
            for (int c = 0; c < 4; c++)
                all = fnv(all, channel[c], 8);
            if (all != want && g_failures < 100)
                printf("data %s range %d noClamp %d: %016llx\n", f->name, r, noClamp, (unsigned long long)all);
            CHECK(all == want);
        }
    }
    free(src);
    free(dst);
}

// ---- geometry: the probe's padded and unequal buffers, with every byte outside the destination rows guarded ----
#define SLOT 4096

static void small_source(const Function *f, uint8_t *src) {
    seed(65);
    for (size_t o = 0; o < SLOT; o++)
        src[o] = (uint8_t)random32();
    if (f->type == TF && !f->toARGB)
        for (size_t o = 0; o + 4 <= SLOT; o += 4) {
            float v = (float)(random32() & 1023) / 1023.0f;
            memcpy(src + o, &v, 4);
        }
}

static void test_geometry(const Function *f) {
    static uint8_t src[SLOT], first[SLOT], second[SLOT];
    const size_t in = pixel_size(f, 1), out = pixel_size(f, 0);
    const Args a = default_args(f);
    small_source(f, src);
    for (int what = 0; what < 3; what++) {
        vImage_Buffer s = { src, 4, 12, 12 * in + 8 }, d = { first, 4, 12, 12 * out + 8 };
        if (what == 0)
            s.rowBytes += 8, d.rowBytes += 16;
        if (what == 1)
            d.width = 6, d.height = 2;
        if (what == 2)
            s.width = 18, s.height = 6, s.rowBytes = 18 * in + 8;
        memset(first, 0xaa, SLOT);
        memset(second, 0x55, SLOT);
        CHECK(f->call(&s, &d, &a) == kvImageNoError);
        d.data = second;
        CHECK(f->call(&s, &d, &a) == kvImageNoError);
        uint64_t hash = FNV_START;
        for (size_t o = 0; o < SLOT; o++) {
            const int inside = o / d.rowBytes < d.height && o % d.rowBytes < d.width * out;
            if (inside)
                hash = fnv(fnv(hash, o, 2), first[o], 1);
            else
                CHECK(first[o] == 0xaa && second[o] == 0x55);
        }
        CHECK(hash == f->geom[what]);
    }
}

// Buffers that end at an inaccessible page: nothing may be read or written past the last pixel.
static void test_bounds(const Function *f) {
    const size_t page = (size_t)sysconf(_SC_PAGESIZE);
    uint8_t *map = mmap(NULL, 4 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    CHECK(map != MAP_FAILED);
    if (map == MAP_FAILED)
        return;
    CHECK(mprotect(map + page, page, PROT_NONE) == 0);
    CHECK(mprotect(map + 3 * page, page, PROT_NONE) == 0);
    const size_t in = pixel_size(f, 1), out = pixel_size(f, 0);
    const Args a = default_args(f);
    for (size_t width = 1; width <= 17; width++) {
        vImage_Buffer s = { map + page - 2 * width * in, 2, width, width * in };
        vImage_Buffer d = { map + 3 * page - 2 * width * out, 2, width, width * out };
        CHECK(f->call(&s, &d, &a) == kvImageNoError);
    }
    munmap(map, 4 * page);
}

// All 256 permute maps against the result without one: to ARGB out[c] = result[map[c]], else in[c] = src[map[c]].
static void test_permute(const Function *f) {
    enum { W = 8, H = 2, BYTES = W * H * 16 };
    uint8_t src[BYTES], moved[BYTES], plain[BYTES], dst[BYTES], want[BYTES];
    const size_t in = pixel_size(f, 1), out = pixel_size(f, 0), element = ELEMENT[f->type];
    seed(63);
    for (size_t o = 0; o < BYTES; o++)
        src[o] = (uint8_t)random32();
    if (f->type == TF && !f->toARGB)
        for (size_t o = 0; o + 4 <= BYTES; o += 4) {
            float v = (float)(random32() & 1023) / 1023.0f;
            memcpy(src + o, &v, 4);
        }
    vImage_Buffer s = { src, H, W, W * in }, d = { plain, H, W, W * out };
    Args a = default_args(f);
    CHECK(f->call(&s, &d, &a) == kvImageNoError);
    for (int m = 0; m < 256; m++) {
        const uint8_t map[4] = { m >> 6, (m >> 4) & 3, (m >> 2) & 3, m & 3 };
        a.map = map;
        s.data = src, d.data = dst;
        CHECK(f->call(&s, &d, &a) == kvImageNoError);
        if (f->toARGB) {
            for (size_t p = 0; p < W * H; p++)
                for (int c = 0; c < 4; c++)
                    memcpy(want + (p * 4 + c) * element, plain + (p * 4 + map[c]) * element, element);
        } else {
            for (size_t p = 0; p < W * H; p++)
                for (int c = 0; c < 4; c++)
                    memcpy(moved + (p * 4 + c) * element, src + (p * 4 + map[c]) * element, element);
            a.map = NULL;
            s.data = moved, d.data = want;
            CHECK(f->call(&s, &d, &a) == kvImageNoError);
        }
        CHECK(memcmp(dst, want, W * H * out) == 0);
    }
}

// Which flags are known, and which errors win.
static void test_errors(const Function *f) {
    static uint8_t src[SLOT], dst[SLOT], clean[SLOT];
    const size_t in = pixel_size(f, 1), out = pixel_size(f, 0);
    const int rgba8 = f->packed == RGBA && f->type == T8;
    const int anyRange = rgba8 || (f->type == TQ12 && (f->packed == RGBA || !f->toARGB));
    vImage_Flags known = kvImageDoNotTile | kvImageGetTempBufferSize;
    if ((f->type == T8 && (f->toARGB || f->packed == RGBA)) || (f->type == T16U && f->toARGB && f->packed == RGBA))
        known |= kvImagePrintDiagnosticsToConsole;
    if (f->type >= TF)
        known |= kvImageDoNotClamp;
    small_source(f, src);
    memset(clean, 0xaa, SLOT);
    memset(dst, 0xaa, SLOT);

    const vImage_Buffer s = { src, 4, 12, 12 * in }, d = { dst, 4, 12, 12 * out };
    vImage_Buffer taller = d, larger = d, empty = d, noData = d, noSource = s;
    larger.width = 13;
    taller.height = 5;
    empty.width = 0;
    noData.data = NULL;
    noSource.data = NULL;
    const Args good = default_args(f);
    Args a = good;
#define UNTOUCHED(call, error) do { CHECK((call) == (error)); CHECK(memcmp(dst, clean, SLOT) == 0); } while (0)

    for (int bit = 0; bit < 32; bit++) {
        a.flags = (vImage_Flags)1 << bit;
        if (known & a.flags) {
            CHECK(f->call(&s, &d, &a) == kvImageNoError);
            memset(dst, 0xaa, SLOT);
        } else {
            UNTOUCHED(f->call(&s, &d, &a), kvImageUnknownFlagsBit);
        }
    }

    // NULL pointers first, then the size, the flags, the arguments, the flag that asks for a size, the empty image
    a = good;
    UNTOUCHED(f->call(NULL, &d, &a), kvImageNullPointerArgument);
    UNTOUCHED(f->call(&s, NULL, &a), kvImageNullPointerArgument);
    a.flags = 0x40000000;
    a.lo = a.hi = 500;
    UNTOUCHED(f->call(&s, &larger, &a), kvImageRoiLargerThanInputBuffer);
    UNTOUCHED(f->call(&s, &taller, &a), kvImageRoiLargerThanInputBuffer);
    UNTOUCHED(f->call(&s, &d, &a), kvImageUnknownFlagsBit);
    a.flags = kvImageGetTempBufferSize;
    UNTOUCHED(f->call(&s, &d, &a), kvImageInvalidParameter);
    UNTOUCHED(f->call(&s, &empty, &a), kvImageInvalidParameter);
    a = good;
    a.flags |= kvImageGetTempBufferSize;
    UNTOUCHED(f->call(&s, &noData, &a), 0);
    UNTOUCHED(f->call(&noSource, &d, &a), 0);
    a = good;
    UNTOUCHED(f->call(&noSource, &empty, &a), kvImageNoError);
    UNTOUCHED(f->call(&noSource, &d, &a), kvImageNullPointerArgument);
    UNTOUCHED(f->call(&s, &noData, &a), kvImageNullPointerArgument);

    a.lo = 940, a.hi = 64;
    UNTOUCHED(f->call(&s, &d, &a), kvImageInvalidParameter);
    a = good;
    a.lo = INT32_MIN, a.hi = INT32_MAX;
    CHECK(f->call(&s, &d, &a) == (anyRange ? kvImageNoError : kvImageInvalidParameter));
    a.lo = INT32_MAX - 1;
    CHECK(f->call(&s, &d, &a) == (anyRange && !rgba8 ? kvImageNoError : kvImageInvalidParameter));
    // nothing is left of these once limited to 0...1023; not probed
    a.lo = 1023, a.hi = 2000;
    CHECK(f->call(&s, &d, &a) == (anyRange && !rgba8 ? kvImageNoError : kvImageInvalidParameter));
    a.lo = -2000, a.hi = 0;
    CHECK(f->call(&s, &d, &a) == (anyRange && !rgba8 ? kvImageNoError : kvImageInvalidParameter));
    a = good;
    a.outMin = 800, a.outMax = 200;
    CHECK(f->call(&s, &d, &a) == (f->type == TQ12 && !f->toARGB ? kvImageInvalidParameter : kvImageNoError));
    memset(dst, 0xaa, SLOT);

    static const uint8_t bad[4][4] = { { 4, 1, 2, 3 }, { 0, 1, 2, 255 }, { 1, 1, 1, 4 }, { 128, 0, 0, 0 } };
    for (int i = 0; i < 4; i++) {
        a = good;
        a.map = bad[i];
        UNTOUCHED(f->call(&s, &d, &a), kvImageInvalidParameter);
        // the two 8-bit RGBA1010102 functions look at the map after these returns
        UNTOUCHED(f->call(&s, &empty, &a), rgba8 ? kvImageNoError : kvImageInvalidParameter);
        a.flags |= kvImageGetTempBufferSize;
        UNTOUCHED(f->call(&s, &d, &a), rgba8 ? kvImageNoError : kvImageInvalidParameter);
    }
#undef UNTOUCHED
}

// The conversions that keep the pixel size work in place.
static void test_in_place(const Function *f) {
    static uint8_t src[SLOT], separate[SLOT], buffer[SLOT];
    if (f->type != T8)
        return;
    small_source(f, src);
    const Args a = default_args(f);
    for (size_t rowBytes = 48; rowBytes <= 56; rowBytes += 8) {
        vImage_Buffer s = { src, 4, 12, 56 }, d = { separate, 4, 12, 56 };
        CHECK(f->call(&s, &d, &a) == kvImageNoError);
        memcpy(buffer, src, SLOT);
        s.data = d.data = buffer;
        d.rowBytes = rowBytes;
        CHECK(f->call(&s, &d, &a) == kvImageNoError);
        for (size_t y = 0; y < 4; y++)
            CHECK(memcmp(buffer + y * rowBytes, separate + y * 56, 48) == 0);
    }
}

// The alpha argument of the XRGB2101010 sources.
static void test_alpha_argument(void) {
    g_name = "alpha argument";
    const uint32_t word = 0;
    const vImage_Buffer s = { (void *)&word, 1, 1, 4 };
    uint32_t pixel[4];
    const vImage_Buffer d = { pixel, 1, 1, 16 };

    static const uint32_t given[] = { 0, 0xbf800000, 0x40000000, 0x3f000000, 0x7fc00000, 0x7f800000, 0xff800000 };
    static const uint32_t asFloat[] = { 0, 0, 0x3f800000, 0x3f000000, 0x7fc00000, 0x3f800000, 0 };
    static const uint16_t asHalf[] = { 0, 0, 0x3c00, 0x3800, 0x7e00, 0x3c00, 0 };
    for (int i = 0; i < 7; i++) {
        CHECK(vImageConvert_XRGB2101010ToARGBFFFF(&s, float_of(given[i]), &d, 0, 1023, NULL, 0) == kvImageNoError);
        CHECK(pixel[0] == asFloat[i]);
        CHECK(vImageConvert_XRGB2101010ToARGB16F(&s, float_of(given[i]), &d, 0, 1023, NULL, 0) == kvImageNoError);
        CHECK((uint16_t)pixel[0] == asHalf[i]);
    }
    // not probed: the header says kvImageDoNotClamp stops the clamping
    CHECK(vImageConvert_XRGB2101010ToARGBFFFF(&s, 2.0f, &d, 0, 1023, NULL, kvImageDoNotClamp) == kvImageNoError);
    CHECK(pixel[0] == 0x40000000);
    CHECK(vImageConvert_XRGB2101010ToARGB16F(&s, 2.0f, &d, 0, 1023, NULL, kvImageDoNotClamp) == kvImageNoError);
    CHECK((uint16_t)pixel[0] == 0x4000);

    CHECK(vImageConvert_XRGB2101010ToARGB8888(&s, 254, &d, 0, 1023, NULL, 0) == kvImageNoError);
    CHECK((uint8_t)pixel[0] == 254);
    CHECK(vImageConvert_XRGB2101010ToARGB16Q12(&s, -32768, &d, 0, 1023, NULL, 0) == kvImageNoError);
    CHECK((uint16_t)pixel[0] == 0x8000);
    CHECK(vImageConvert_XRGB2101010ToARGB16U(&s, 65534, &d, 0, 1023, NULL, 0) == kvImageNoError);
    CHECK((uint16_t)pixel[0] == 65534);
}

// Apple rounds the pixels after the last whole vector of a row another way. The values are from guest probe G-XM67.
static void test_row_tails(void) {
    g_name = "row tails";
    enum { WIDTH = 15 };
    uint32_t in[WIDTH];
    int16_t q[WIDTH * 4];
    float f[WIDTH * 4];
    const vImage_Buffer s = { in, 1, WIDTH, sizeof(in) };
    const vImage_Buffer qd = { q, 1, WIDTH, sizeof(q) }, fd = { f, 1, WIDTH, sizeof(f) };

    // black below the video range, from RGBA1010102: exact in the last width % 8 pixels
    memset(in, 0, sizeof(in));
    CHECK(vImageConvert_RGBA1010102ToARGB16Q12(&s, &qd, 64, 940, NULL, 0) == kvImageNoError);
    for (int x = 0; x < WIDTH; x++)
        CHECK(q[x * 4] == 0 && q[x * 4 + 1] == (x < 8 ? -299 : -298) && q[x * 4 + 3] == q[x * 4 + 1]);
    CHECK(vImageConvert_ARGB2101010ToARGB16Q12(&s, &qd, 64, 940, NULL, 0) == kvImageNoError);
    CHECK(q[1] == -299 && q[14 * 4 + 1] == -299);

    // white above the video range: exactly 1 in the last width % 4 pixels only
    memset(in, 0xff, sizeof(in));
    CHECK(vImageConvert_ARGB2101010ToARGBFFFF(&s, &fd, 64, 940, NULL, 0) == kvImageNoError);
    for (int x = 0; x < WIDTH; x++)
        CHECK(f[x * 4] == 1.0f && bits_of(f[x * 4 + 1]) == (x < 12 ? 0x3f7fffff : 0x3f800000));
    // unclamped, the last pixels stay above 1 too
    CHECK(vImageConvert_ARGB2101010ToARGBFFFF(&s, &fd, 64, 940, NULL, kvImageDoNotClamp) == kvImageNoError);
    CHECK(f[1] > 1.09f && f[14 * 4 + 1] == f[1]);

    // the factor for 8 bits is rounded up: 3 of 18 is 42.5
    const uint32_t narrow = 103u << 20 | 100u << 10 | 118;
    const vImage_Buffer ns = { (void *)&narrow, 1, 1, 4 };
    uint8_t b[4];
    const vImage_Buffer bd = { b, 1, 1, 4 };
    CHECK(vImageConvert_ARGB2101010ToARGB8888(&ns, &bd, 100, 118, NULL, 0) == kvImageNoError);
    CHECK(b[1] == 43 && b[2] == 0 && b[3] == 255);
}

// Where Apple's results are not copied.
static void test_differences(void) {
    g_name = "differences";
    // opaque alpha with the video range: Apple gives 4095 in whole vectors of 8 pixels
    uint32_t opaque[8];
    for (int i = 0; i < 8; i++)
        opaque[i] = 3u << 30;
    const vImage_Buffer s = { opaque, 1, 8, sizeof(opaque) };
    int16_t q[8 * 4];
    const vImage_Buffer qd = { q, 1, 8, sizeof(q) };
    CHECK(vImageConvert_ARGB2101010ToARGB16Q12(&s, &qd, 64, 940, NULL, 0) == kvImageNoError);
    CHECK(q[0] == 4096);

    // limits outside the field: Apple ORs the excess into the neighbouring fields
    const int16_t extremes[4] = { 0, 32767, -32768, 0 };
    const vImage_Buffer es = { (void *)extremes, 1, 1, 8 };
    uint32_t word;
    const vImage_Buffer wd = { &word, 1, 1, 4 };
    CHECK(vImageConvert_ARGB16Q12ToARGB2101010(&es, &wd, 0, 1023, -5, 5000, NULL, 0) == kvImageNoError);
    CHECK(word == 1023u << 20);

    // floats beyond int32 once rangeMin is added, +inf included: Apple wraps them to rangeMin, or 0 unclamped
    const float special[4] = { INFINITY, INFINITY, -INFINITY, NAN };
    const vImage_Buffer fs = { (void *)special, 1, 1, 16 };
    for (int noClamp = 0; noClamp < 2; noClamp++) {
        const vImage_Flags flags = noClamp ? kvImageDoNotClamp : 0;
        CHECK(vImageConvert_ARGBFFFFToARGB2101010(&fs, &wd, 64, 940, NULL, flags) == kvImageNoError);
        const uint32_t low = noClamp ? 0 : 64, high = noClamp ? 1023 : 940;
        CHECK(word == (3u << 30 | high << 20 | low << 10 | 64));
    }
    const float huge[4] = { 1e30f, 1e30f, -1e30f, 0.5f };
    const vImage_Buffer hs = { (void *)huge, 1, 1, 16 };
    CHECK(vImageConvert_ARGBFFFFToARGB2101010(&hs, &wd, 64, 940, NULL, 0) == kvImageNoError);
    CHECK(word == (3u << 30 | 940u << 20 | 64u << 10 | 502));
}

int main(void) {
    for (size_t i = 0; i < COUNT; i++) {
        const Function *f = &FUNCTIONS[i];
        g_name = f->name;
        test_data(f);
        test_geometry(f);
        test_bounds(f);
        test_permute(f);
        test_errors(f);
        test_in_place(f);
    }
    test_alpha_argument();
    test_row_tails();
    test_differences();
    printf("vimage_10bit_c41e: %s (%d failures)\n", g_failures ? "FAILED" : "PASS", g_failures);
    return g_failures ? 1 : 0;
}
