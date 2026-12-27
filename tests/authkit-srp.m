// Copyright (C) 2026 Lubos Dolezel
//
// The cryptography of darling-appleid (src/private-frameworks/AuthKit/tool), Darling's own code. Vectors:
//   - RFC 5054, appendix B (1024-bit group, SHA-1), for the calculation of the shared secret,
//   - authkit-srp-vectors.h, made with other implementations by authkit-srp-vectors.py, for the variant of Apple's service.
// The program contacts nobody. To build it, with the headers and the libcrypto of LibreSSL or OpenSSL:
//   T=src/private-frameworks/AuthKit/tool
//   clang -fno-objc-arc -I$T -I<libressl>/include tests/authkit-srp.m $T/DAICrypto.m $T/DAISRPClient.m <libcrypto>
//     -framework Foundation -o authkit-srp
#import "DAICrypto.h"
#import "DAISRPClient.h"
#include <stdio.h>
#include "authkit-srp-vectors.h"

static int failures;

static void check(BOOL condition, const char *name, const char *what)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s: %s\n", name, what);
        failures++;
    }
}

static NSMutableData *data(const char *hex)
{
    NSMutableData *result = [NSMutableData data];
    unsigned int byte;

    for (; sscanf(hex, "%2x", &byte) == 1; hex += 2) {
        unsigned char value = byte;
        [result appendBytes:&value length:1];
    }
    return result;
}

static DAISecret *secret(const char *hex)
{
    NSData *bytes = data(hex);
    return [DAISecret secretWithBytes:[bytes bytes] length:[bytes length]];
}

static BOOL equal(DAISecret *value, const char *hex)
{
    return value != nil && DAIEqualBytes(data(hex), [value bytes], [value length]);
}

static NSData *changed(NSData *original, NSUInteger position)
{
    NSMutableData *copy = [[original mutableCopy] autorelease];
    ((unsigned char *)[copy mutableBytes])[position] ^= 1;
    return copy;
}

// RFC 5054, appendix A (1024-bit group) and appendix B
static const char kRFCPrime[] =
    "EEAF0AB9ADB38DD69C33F80AFA8FC5E86072618775FF3C0B9EA2314C9C256576D674DF7496EA81D3383B4813D692C6E0E0D5D8E250B98BE4"
    "8E495C1D6089DAD15DC7D7B46154D6B6CE8EF4AD69B15D4982559B297BCF1885C529F566660E57EC68EDBC3C05726CC02FD4CBF4976EAA9A"
    "FD5138FE8376435B9FC61D2FC0EB06E3";
static const char kRFCSalt[] =
    "BEB25379D1A8581EB5A727673A2441EE";
static const char kRFCx[] =
    "94B7555AABE9127CC58CCF4993DB6CF84D16C124";
static const char kRFCa[] =
    "60975527035CF2AD1989806F0407210BC81EDC04E2762A56AFD529DDDA2D4393";
static const char kRFCA[] =
    "61D5E490F6F1B79547B0704C436F523DD0E560F0C64115BB72557EC44352E8903211C04692272D8B2D1A5358A2CF1B6E0BFCF99F921530EC"
    "8E39356179EAE45E42BA92AEACED825171E1E8B9AF6D9C03E1327F44BE087EF06530E69F66615261EEF54073CA11CF5858F0EDFDFE15EFEA"
    "B349EF5D76988A3672FAC47B0769447B";
static const char kRFCB[] =
    "BD0C61512C692C0CB6D041FA01BB152D4916A1E77AF46AE105393011BAF38964DC46A0670DD125B95A981652236F99D9B681CBF87837EC99"
    "6C6DA04453728610D0C6DDB58B318885D7D82C7F8DEB75CE7BD4FBAA37089E6F9C6059F388838E7A00030B331EB76840910440B1B27AAEAE"
    "EB4012B7D7665238A8E3FB004B117B58";
static const char kRFCS[] =
    "B0DC82BABCF30674AE450C0287745E7990A3381F63B387AAF271A10D233861E359B48220F7C4693C9AE12B0A6F67809F0876E2D013800D6C"
    "41BB59B6D5979B5C00A172B4A2A5903A0BDCAF8A709585EB2AFAFA8F3499B200210DCC1F10EB33943CD67FC88A2F39A4BE5BEC4EC0A3212D"
    "C346D7E474B29EDE8A469FFECA686E5A";

static void testRFC5054(void)
{
    DAISRPClient *client = [[[DAISRPClient alloc] initWithPrime:data(kRFCPrime) generator:data("02") digest:CC_SHA1
        digestLength:CC_SHA1_DIGEST_LENGTH secret:secret(kRFCa)] autorelease];
    unsigned char K[CC_SHA1_DIGEST_LENGTH], M2[CC_SHA1_DIGEST_LENGTH];
    NSMutableData *input = [NSMutableData data];

    check([[client publicValue] isEqual:data(kRFCA)], "RFC 5054", "A");
    check([client takeServerValue:data(kRFCB) salt:data(kRFCSalt) userName:@"alice" privateKey:secret(kRFCx)], "RFC 5054",
        "B is accepted");

    // The RFC has no proofs, but gives S; K is its hash. The client gives K only for a correct M2 = H(A | M1 | K).
    CC_SHA1([data(kRFCS) bytes], (CC_LONG)[data(kRFCS) length], K);
    [input appendData:data(kRFCA)];
    [input appendData:[client proof]];
    [input appendBytes:K length:sizeof K];
    CC_SHA1([input bytes], (CC_LONG)[input length], M2);

    DAISecret *result = [client sessionKeyForServerProof:[NSData dataWithBytes:M2 length:sizeof M2]];

    check(result && DAIEqualBytes([NSData dataWithBytes:K length:sizeof K], [result bytes], [result length]), "RFC 5054",
        "K = H(S)");
}

static void testExchanges(void)
{
    for (size_t i = 0; i < sizeof kExchanges / sizeof *kExchanges; i++) {
        const char *name = kExchanges[i].name;
        NSString *user = [NSString stringWithUTF8String:kExchanges[i].user];
        NSData *A = data(kExchanges[i].A), *B = data(kExchanges[i].B), *salt = data(kExchanges[i].salt);
        NSData *M1 = data(kExchanges[i].M1), *M2 = data(kExchanges[i].M2);
        DAISecret *P = secret(kExchanges[i].P);
        DAISRPClient *client = [[[DAISRPClient alloc] initWithPrime:data(kPrime2048) generator:data("02") digest:CC_SHA256
            digestLength:CC_SHA256_DIGEST_LENGTH secret:secret(kExchanges[i].a)] autorelease];

        check([client sessionKeyForServerProof:M2] == nil && [client sessionKeyForServerProof:nil] == nil, name, "no key at first");
        check([[client publicValue] isEqual:A], name, "A");
        check([client takeServerValue:B salt:salt userName:user password:P], name, "B is accepted");
        check([[client proof] isEqual:M1], name, "M1");
        check(equal([client sessionKeyForServerProof:M2], kExchanges[i].K), name, "K");

        for (NSUInteger position = 0; position < [M2 length]; position++) {
            check([client sessionKeyForServerProof:changed(M2, position)] == nil, name, "a wrong M2");
        }
        check([client sessionKeyForServerProof:[M2 subdataWithRange:NSMakeRange(0, 31)]] == nil, name, "a short M2");
        check([client sessionKeyForServerProof:[NSData data]] == nil && [client sessionKeyForServerProof:nil] == nil, name, "no M2");

        // With leading zeros it is still the same number.
        NSMutableData *padded = [NSMutableData dataWithLength:256 - [B length]];

        [padded appendData:B];
        check([client takeServerValue:padded salt:salt userName:user password:P] && [[client proof] isEqual:M1], name,
            "B with leading zeros");
        check([client takeServerValue:B salt:salt userName:@"other" password:P] && ![[client proof] isEqual:M1], name,
            "another user name");
    }
}

static void testServerValues(void)
{
    DAISRPClient *client = [[[DAISRPClient alloc] init] autorelease], *other = [[[DAISRPClient alloc] init] autorelease];
    NSMutableData *larger = data(kPrime2048);

    ((unsigned char *)[larger mutableBytes])[0]++;
    check(client && ![[client publicValue] isEqual:[other publicValue]], "init", "the secret is random");
    for (NSData *B in [NSArray arrayWithObjects:[NSData data], data("00"), [NSMutableData dataWithLength:256], data(kPrime2048), larger,
             [NSMutableData dataWithLength:257], nil]) {
        check(![client takeServerValue:B salt:data("00") userName:@"u" password:secret("00")], "server value", "0, N and more");
        check([client proof] == nil && [client sessionKeyForServerProof:[NSMutableData dataWithLength:32]] == nil, "server value",
            "no results");
    }
}

static void testOthers(void)
{
    DAISecret *hash = DAISHA256(secret(kPasswordHex)), *key = secret(kSessionKey);
    NSData *salt = data(kStretchSalt), *spd = data(kSessionData), *token = data(kApplicationToken);

    check(equal(DAIStretchedPassword(hash, @"s2k", salt, kStretchIterations), kStretchedS2K), "stretching", "s2k");
    check(equal(DAIStretchedPassword(hash, @"s2k_fo", salt, kStretchIterations), kStretchedS2KFO), "stretching", "s2k_fo");
    check(DAIStretchedPassword(hash, @"other", salt, kStretchIterations) == nil, "stretching", "unknown protocol");

    check(equal(DAIDecryptSessionData(key, spd), kPlain), "session data", "decryption");
    check([[[DAIDecryptSessionData(key, spd) dictionaryFromPropertyList] objectForKey:@"key"] isEqual:@"value"], "session data",
        "property list");
    check(DAIDecryptSessionData(key, [spd subdataWithRange:NSMakeRange(0, [spd length] - 1)]) == nil, "session data", "length");
    check(DAIDecryptSessionData(key, [NSData data]) == nil, "session data", "empty");
    check([DAIDecryptSessionData(secret(kStretchedS2K), spd) dictionaryFromPropertyList] == nil, "session data", "wrong key");

    check(equal(DAIDecryptApplicationToken(key, token), kPlain), "application token", "decryption");
    // The header, the vector, the ciphertext and the tag are all protected.
    for (NSUInteger position = 0; position < [token length]; position++) {
        check(DAIDecryptApplicationToken(key, changed(token, position)) == nil, "application token", "changed");
        check(DAIDecryptApplicationToken(key, [token subdataWithRange:NSMakeRange(0, position)]) == nil, "application token", "cut off");
    }
    check(DAIDecryptApplicationToken(secret(kStretchedS2K), token) == nil, "application token", "wrong key");
    check(DAIDecryptApplicationToken(secret("00"), token) == nil, "application token", "short key");
}

int main(void)
{
    @autoreleasepool {
        testRFC5054();
        testExchanges();
        testServerValues();
        testOthers();
    }
    if (failures == 0) {
        printf("PASS: authkit-srp\n");
    }
    return failures ? 1 : 0;
}
