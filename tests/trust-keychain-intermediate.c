// Copyright (C) 2026 Lubos Dolezel
//
// A trust evaluation of a user process finds intermediate certificates in the user's keychain search list: the
// leaf is evaluated against a root given as the only anchor, and the intermediate that links them exists only in a
// keychain that was added to the search list. The three certificates are throw-away test certificates (EC P-256,
// created with openssl for this test; no relation to any real CA).
#include <Security/Security.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char *kRootB64 =
    "MIIBnzCCAUWgAwIBAgIUKq2whuHTggSn3MO06kMbc0Pdb/8wCgYIKoZIzj0EAwIw"
    "HDEaMBgGA1UEAwwRRGFybGluZyBUZXN0IFJvb3QwIBcNMjYxMjE5MTUyMDU2WhgP"
    "MjEyNjExMjUxNTIwNTZaMBwxGjAYBgNVBAMMEURhcmxpbmcgVGVzdCBSb290MFkw"
    "EwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEKBHOHOBlRa8WwigNI/xuKL+huU6UMy36"
    "NDt6wE3QvtkwIssopAN7ykzHDbLXFQy9MjG0L+BvOQ7bh3G2qYjcZKNjMGEwHQYD"
    "VR0OBBYEFOni1X8VA0bUhMQXz40b1xKABa7OMB8GA1UdIwQYMBaAFOni1X8VA0bU"
    "hMQXz40b1xKABa7OMA8GA1UdEwEB/wQFMAMBAf8wDgYDVR0PAQH/BAQDAgEGMAoG"
    "CCqGSM49BAMCA0gAMEUCICxPPZ3hLMW+ekFhDRQp5L5w3ZO6hri+Rzo7+PuGOvTq"
    "AiEAm7uUSIBkceId5/Pg9DQItL+iE/hJbYn7bQQcE/NfuoA="
;
static const char *kIntB64 =
    "MIIBqzCCAVCgAwIBAgIUX62bTjoy4/c0ZahBbW6w1PBhuwswCgYIKoZIzj0EAwIw"
    "HDEaMBgGA1UEAwwRRGFybGluZyBUZXN0IFJvb3QwIBcNMjYxMjE5MTUyMDU2WhgP"
    "MjEyNTA3MTMxNTIwNTZaMCQxIjAgBgNVBAMMGURhcmxpbmcgVGVzdCBJbnRlcm1l"
    "ZGlhdGUwWTATBgcqhkjOPQIBBggqhkjOPQMBBwNCAAR4lzXrhJ77qpQNExPkaOMy"
    "kG/fCc5LlXg+WdY3gKQj/K5Z5NXeIyEP77U6cAhIjFFx91mTh6UMy//7J2vyCLEi"
    "o2YwZDASBgNVHRMBAf8ECDAGAQH/AgEAMA4GA1UdDwEB/wQEAwIBBjAdBgNVHQ4E"
    "FgQUNOOG1wxEMzB8lIFw4Bh+awFX+acwHwYDVR0jBBgwFoAU6eLVfxUDRtSExBfP"
    "jRvXEoAFrs4wCgYIKoZIzj0EAwIDSQAwRgIhAIg17x6hDV4hNDZoe7bW4euIELfG"
    "ah+fJI0446y6Z9+PAiEAt5rmHcJBslt/IV0WMEF/qh2IzPcdSkKT6i+TjeqoxFI="
;
static const char *kLeafB64 =
    "MIIBuTCCAV+gAwIBAgIUXGZmSFwNBGArUmOUTsmVPCbLM1EwCgYIKoZIzj0EAwIw"
    "JDEiMCAGA1UEAwwZRGFybGluZyBUZXN0IEludGVybWVkaWF0ZTAgFw0yNjEyMTkx"
    "NTIwNTZaGA8yMTIyMTAxNzE1MjA1NlowHDEaMBgGA1UEAwwRRGFybGluZyBUZXN0"
    "IExlYWYwWTATBgcqhkjOPQIBBggqhkjOPQMBBwNCAAS7iQHD+o+R35grYUBvQ+ng"
    "QzEqdQe0ItxqVOBK1YlLpaP+xn7s0hrOB8vIlBMUk3wsMDJq0bYXjfVVqrYOYXw3"
    "o3UwczAMBgNVHRMBAf8EAjAAMA4GA1UdDwEB/wQEAwIHgDATBgNVHSUEDDAKBggr"
    "BgEFBQcDAzAdBgNVHQ4EFgQURaJaAuWVictLFJP5ski9u5Y4W9YwHwYDVR0jBBgw"
    "FoAUNOOG1wxEMzB8lIFw4Bh+awFX+acwCgYIKoZIzj0EAwIDSAAwRQIhAKTwYgk9"
    "865HqYj6r1ZqVZw6bJ/gvpF/IpT6WD4Cmm2MAiA9TsaQXK0pb6BH1vtbgPOMgS+1"
    "50riqagCj9NQxioYYQ=="
;

static SecCertificateRef cert_from_b64(const char *b64)
{
    CFStringRef s = CFStringCreateWithCString(NULL, b64, kCFStringEncodingASCII);
    SecTransformRef dec = NULL;
    CFErrorRef err = NULL;
    CFDataRef der = NULL;
    CFDataRef in = CFStringCreateExternalRepresentation(NULL, s, kCFStringEncodingASCII, 0);
    dec = SecDecodeTransformCreate(kSecBase64Encoding, &err);
    if (dec) {
        SecTransformSetAttribute(dec, kSecTransformInputAttributeName, in, &err);
        der = SecTransformExecute(dec, &err);
        CFRelease(dec);
    }
    CFRelease(in);
    CFRelease(s);
    if (!der)
        return NULL;
    SecCertificateRef c = SecCertificateCreateWithData(NULL, der);
    CFRelease(der);
    return c;
}

static int evaluate(SecCertificateRef leaf, SecCertificateRef root)
{
    SecPolicyRef policy = SecPolicyCreateBasicX509();
    SecTrustRef trust = NULL;
    CFArrayRef certs = CFArrayCreate(NULL, (const void **)&leaf, 1, &kCFTypeArrayCallBacks);
    if (SecTrustCreateWithCertificates(certs, policy, &trust) != errSecSuccess)
        return -1;
    CFArrayRef anchors = CFArrayCreate(NULL, (const void **)&root, 1, &kCFTypeArrayCallBacks);
    SecTrustSetAnchorCertificates(trust, anchors);
    SecTrustSetAnchorCertificatesOnly(trust, true);
    SecTrustResultType result = kSecTrustResultInvalid;
    OSStatus st = SecTrustEvaluate(trust, &result);
    CFRelease(anchors);
    CFRelease(certs);
    CFRelease(trust);
    CFRelease(policy);
    if (st != errSecSuccess)
        return 0;
    return result == kSecTrustResultUnspecified || result == kSecTrustResultProceed;
}

int main(void)
{
    SecCertificateRef root = cert_from_b64(kRootB64), inter = cert_from_b64(kIntB64), leaf = cert_from_b64(kLeafB64);
    if (!root || !inter || !leaf) {
        fprintf(stderr, "FAIL: cannot decode the test certificates\n");
        return 1;
    }
    // No evaluation before the keychain is in the search list: the trust service caches the parents it found.

    char path[] = "/tmp/trust-keychain-intermediate.XXXXXX";
    if (!mkdtemp(path)) {
        perror("mkdtemp");
        return 1;
    }
    char kcpath[256];
    snprintf(kcpath, sizeof kcpath, "%s/test.keychain", path);
    SecKeychainRef kc = NULL;
    if (SecKeychainCreate(kcpath, 4, "test", false, NULL, &kc) != errSecSuccess) {
        fprintf(stderr, "FAIL: cannot create the keychain\n");
        return 1;
    }
    if (SecCertificateAddToKeychain(inter, kc) != errSecSuccess) {
        fprintf(stderr, "FAIL: cannot add the intermediate to the keychain\n");
        return 1;
    }
    CFArrayRef list = CFArrayCreate(NULL, (const void **)&kc, 1, &kCFTypeArrayCallBacks);
    if (SecKeychainSetSearchList(list) != errSecSuccess) {
        fprintf(stderr, "FAIL: cannot set the search list\n");
        return 1;
    }
    // the search list reaches the trust service through the preferences, which can take a moment
    int ok = 0;
    for (int i = 0; i < 50 && ok != 1; i++) {
        ok = evaluate(leaf, root);
        if (ok != 1)
            usleep(100000);
    }
    SecKeychainDelete(kc);
    rmdir(path);
    if (ok != 1) {
        fprintf(stderr, "FAIL: the intermediate of the search list keychain was not used (%d)\n", ok);
        return 1;
    }
    printf("PASS: trust-keychain-intermediate\n");
    return 0;
}
