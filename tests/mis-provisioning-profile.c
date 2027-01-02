// Copyright (C) 2026 Lubos Dolezel
//
// libmis reads provisioning profiles: a profile is created from a CMS message whose content is a property
// list, and the functions of the library hand out the values of the property list. The fixture is a throw-away
// profile that was made for this test: a property list with the documented provisioning profile keys, signed
// with openssl cms by a self-signed certificate that exists only for this (no relation to any real team or
// device).
#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>
#include <dlfcn.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static const char* kProfileB64 =
    "MIINpQYJKoZIhvcNAQcCoIINljCCDZICAQExDTALBglghkgBZQMEAgEwgghNBgkq"
    "hkiG9w0BBwGgggg+BIIIOjw/eG1sIHZlcnNpb249IjEuMCIgZW5jb2Rpbmc9IlVU"
    "Ri04Ij8+CjwhRE9DVFlQRSBwbGlzdCBQVUJMSUMgIi0vL0FwcGxlLy9EVEQgUExJ"
    "U1QgMS4wLy9FTiIgImh0dHA6Ly93d3cuYXBwbGUuY29tL0RURHMvUHJvcGVydHlM"
    "aXN0LTEuMC5kdGQiPgo8cGxpc3QgdmVyc2lvbj0iMS4wIj48ZGljdD4KPGtleT5B"
    "cHBJRE5hbWU8L2tleT48c3RyaW5nPlRlc3QgQXBwPC9zdHJpbmc+CjxrZXk+QXBw"
    "bGljYXRpb25JZGVudGlmaWVyUHJlZml4PC9rZXk+PGFycmF5PjxzdHJpbmc+VEVB"
    "TTEyMzQ1Njwvc3RyaW5nPjwvYXJyYXk+CjxrZXk+Q3JlYXRpb25EYXRlPC9rZXk+"
    "PGRhdGU+MjAyNi0wMS0wMlQwMzowNDowNVo8L2RhdGU+CjxrZXk+UGxhdGZvcm08"
    "L2tleT48YXJyYXk+PHN0cmluZz5pT1M8L3N0cmluZz48L2FycmF5Pgo8a2V5PkRl"
    "dmVsb3BlckNlcnRpZmljYXRlczwva2V5PjxhcnJheT48ZGF0YT5NSUlERERDQ0Fm"
    "U2dBd0lCQWdJVVdSdUREd0dKYkd3dVU0blRScDQ5L3p4c3FNY3dEUVlKS29aSWh2"
    "Y05BUUVMQlFBd0pqRWtNQ0lHQTFVRUF3d2JSR0Z5YkdsdVp5QlVaWE4wSUZCeWIy"
    "WnBiR1VnVTJsbmJtVnlNQjRYRFRJMk1USXhPVEUxTVRJek1Wb1hEVEkzTURFeE9E"
    "RTFNVEl6TVZvd0pqRWtNQ0lHQTFVRUF3d2JSR0Z5YkdsdVp5QlVaWE4wSUZCeWIy"
    "WnBiR1VnVTJsbmJtVnlNSUlCSWpBTkJna3Foa2lHOXcwQkFRRUZBQU9DQVE4QU1J"
    "SUJDZ0tDQVFFQTVISWx4cUdEeHZPNjl0aE5IczBNK2VIMUVpWG1QQnBlUFNEU1JB"
    "cEhqbXlWQ1BwSUV0R2M2Y2RoUjhvaXJyRUJ0Z05pNy9VcWhRcDNhWGkxUnZ5TXcv"
    "K29iazF3RHlDSmtCanduaGtneFlmME94emFtUjJzN1RRNUsyYjEzU2xtZ3l4L2R4"
    "M1Q3ZHo4QmlVbEx3Q3BxMmNQaDJic21zVDZLUGpZMWtHV3p1VUROODZMeUNqNGRa"
    "dXJ0aU9FWk9HRXkvSjlUUVNKbTdqc2NRcWl5Uy9uNHNmNGt5dmhMeGc5RzhxM2RU"
    "RkZuUTBIZVFKUGw4NW0vV2RaZUtVTS9pQ1cxNEg4L1hsNTRjaG1HWTZRZjZXaXN6"
    "Tm5NWW82R3l2RkJsQWlmUjczZEFmRktaTzdNUW53RmR3NzEvNTlZelZ0OVlCTjQ3"
    "OXR6VnArcVZnMmF3YkxUUUlEQVFBQm96SXdNREFkQmdOVkhRNEVGZ1FVazVSOGJH"
    "N1R5S1NHWkQyaEhXTjBaSFZNWnlZd0R3WURWUjBUQVFIL0JBVXdBd0VCL3pBTkJn"
    "a3Foa2lHOXcwQkFRc0ZBQU9DQVFFQXVEejQ1bXZSd2pJeUU4Unh4S2dSaHpia0Za"
    "TzVZb2FkN0RQZFFXcnkyUElBTXJKWkpWbmpKa2R3czBkNWE3WHhBVnFkcElQcC9S"
    "dUdVcjdYYnFXbmVTMC82V1hFRTBrcm5OOU9qSEtnOURNVlVaRDhLUkNaRlFnbktP"
    "UCtSUlQ0YzM2WGlCRzdxZnlNWmZsZmpqN0VmU2o2dExFSDdPZnlFMzl2VzZvbEZ6"
    "K2hRbUp5ZitsTit0YjcxWkxYeEZLd1VXRGQ4QWs3WDZnenhsRVhHMUp4eDhFbFI3"
    "MXJtWXBFbmFOWjhqTEV4bFVZbzM3MEd3RStXMktVSEIrODVLVnA5ajF0R0JieHJ6"
    "ZWlYZlB0M1NmU08vbyt0eUFhR0JHWUlyTlFiNmg2RXBKMU1KZk5USXBvMHFZbFFp"
    "a2grZWV4aEV6eFloQUl3Y01GQXFWK0xQRjZaZz09PC9kYXRhPjwvYXJyYXk+Cjxr"
    "ZXk+RW50aXRsZW1lbnRzPC9rZXk+PGRpY3Q+PGtleT5hcHBsaWNhdGlvbi1pZGVu"
    "dGlmaWVyPC9rZXk+PHN0cmluZz5URUFNMTIzNDU2Lm9yZy5leGFtcGxlLnRlc3Q8"
    "L3N0cmluZz48a2V5PmdldC10YXNrLWFsbG93PC9rZXk+PHRydWUvPjwvZGljdD4K"
    "PGtleT5FeHBpcmF0aW9uRGF0ZTwva2V5PjxkYXRlPjIwMjctMDEtMDJUMDM6MDQ6"
    "MDVaPC9kYXRlPgo8a2V5Pk5hbWU8L2tleT48c3RyaW5nPlRlc3QgcHJvZmlsZTwv"
    "c3RyaW5nPgo8a2V5PlByb3Zpc2lvbmVkRGV2aWNlczwva2V5PjxhcnJheT48c3Ry"
    "aW5nPjAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDE8L3N0"
    "cmluZz48L2FycmF5Pgo8a2V5PlRlYW1JZGVudGlmaWVyPC9rZXk+PGFycmF5Pjxz"
    "dHJpbmc+VEVBTTEyMzQ1Njwvc3RyaW5nPjwvYXJyYXk+CjxrZXk+VGltZVRvTGl2"
    "ZTwva2V5PjxpbnRlZ2VyPjM2NTwvaW50ZWdlcj4KPGtleT5VVUlEPC9rZXk+PHN0"
    "cmluZz4xMTExMTExMS0yMjIyLTMzMzMtNDQ0NC01NTU1NTU1NTU1NTU8L3N0cmlu"
    "Zz4KPGtleT5WZXJzaW9uPC9rZXk+PGludGVnZXI+MTwvaW50ZWdlcj4KPC9kaWN0"
    "PjwvcGxpc3Q+CqCCAxAwggMMMIIB9KADAgECAhRZG4MPAYlsbC5TidNGnj3/PGyo"
    "xzANBgkqhkiG9w0BAQsFADAmMSQwIgYDVQQDDBtEYXJsaW5nIFRlc3QgUHJvZmls"
    "ZSBTaWduZXIwHhcNMjYxMjE5MTUxMjMxWhcNMjcwMTE4MTUxMjMxWjAmMSQwIgYD"
    "VQQDDBtEYXJsaW5nIFRlc3QgUHJvZmlsZSBTaWduZXIwggEiMA0GCSqGSIb3DQEB"
    "AQUAA4IBDwAwggEKAoIBAQDkciXGoYPG87r22E0ezQz54fUSJeY8Gl49INJECkeO"
    "bJUI+kgS0Zzpx2FHyiKusQG2A2Lv9SqFCndpeLVG/IzD/6huTXAPIImQGPCeGSDF"
    "h/Q7HNqZHaztNDkrZvXdKWaDLH93HdPt3PwGJSUvAKmrZw+HZuyaxPoo+NjWQZbO"
    "5QM3zovIKPh1m6u2I4Rk4YTL8n1NBImbuOxxCqLJL+fix/iTK+EvGD0byrd1MUWd"
    "DQd5Ak+Xzmb9Z1l4pQz+IJbXgfz9eXnhyGYZjpB/paKzM2cxijobK8UGUCJ9Hvd0"
    "B8Upk7sxCfAV3DvX/n1jNW31gE3jv23NWn6pWDZrBstNAgMBAAGjMjAwMB0GA1Ud"
    "DgQWBBSTlHxsbtPIpIZkPaEdY3RkdUxnJjAPBgNVHRMBAf8EBTADAQH/MA0GCSqG"
    "SIb3DQEBCwUAA4IBAQC4PPjma9HCMjITxHHEqBGHNuQVk7lihp3sM91BavLY8gAy"
    "slklWeMmR3CzR3lrtfEBWp2kg+n9G4ZSvtdupad5LT/pZcQTSSuc306McqD0MxVR"
    "kPwpEJkVCCco4/5FFPhzfpeIEbup/Ixl+V+OPsR9KPq0sQfs5/ITf29bqiUXP6FC"
    "YnJ/6U361vvVktfEUrBRYN3wCTtfqDPGURcbUnHHwSVHvWuZikSdo1nyMsTGVRij"
    "fvQbAT5bYpQcH7zkpWn2PW0YFvGvN6Jd8+3dJ9I7+j63IBoYEZgis1BvqHoSknUw"
    "l81MimjSpiVCKSH557GETPFiEAjBwwUCpX4s8XpmMYICFzCCAhMCAQEwPjAmMSQw"
    "IgYDVQQDDBtEYXJsaW5nIFRlc3QgUHJvZmlsZSBTaWduZXICFFkbgw8BiWxsLlOJ"
    "00aePf88bKjHMAsGCWCGSAFlAwQCAaCBrTAYBgkqhkiG9w0BCQMxCwYJKoZIhvcN"
    "AQcBMBwGCSqGSIb3DQEJBTEPFw0yNjEyMTkxNTEyMzFaMC8GCSqGSIb3DQEJBDEi"
    "BCAfF40c41h067P9M1nrDvvpqpDD9Q4Jq+y5Ytr6KnupJjBCBgkqhkiG9w0BCQ8x"
    "NTAzMAsGCWCGSAFlAwQBKjALBglghkgBZQMEARYwCwYJYIZIAWUDBAECMAoGCCqG"
    "SIb3DQMHMA0GCSqGSIb3DQEBAQUABIIBAAKnTCiGqimYt6Ht42nx7Nn7E9IU5O+2"
    "xEqe9A/mSA2cvXHBrO1uNqm4EErbJTgaYFi3p8rxOKGDrQ9BB8tiSy6CjxWunnVH"
    "dMO1KT+GLLVx2Qts5Ownigsh98EMO6PVftPt0zQdm5q/+RoPWCvJg6sO7X26yzEe"
    "DmY9P1rgNo0BvYLkKL37stsN4G4rmxTzJHoZ359tKPrNT6zeRoAyw0rPCm4Q9/mg"
    "S3SvdpZNqf7QUHicxPbs6rx+SnMS9pDR4s9T3WD99YiEIQ/C0PdYnl1pKkn008KD"
    "GVXv/f7OL2gLbyMcL42YRrka6LyD6Pc5JZdqiTAF/qHP5qjhuWezaq4="
    ;

static int failures;
#define CHECK(cond, what) do { if (!(cond)) { fprintf(stderr, "FAIL: %s\n", what); failures++; } } while (0)

typedef void* (*create_fn)(void*, CFDataRef);
typedef CFTypeRef (*get_fn)(void*);
typedef CFTypeRef (*get_key_fn)(void*, CFStringRef);
typedef bool (*bool_fn)(void*);

static CFDataRef decode_base64(const char* text) {
    CFStringRef string = CFStringCreateWithCString(NULL, text, kCFStringEncodingASCII);
    CFDataRef in = CFStringCreateExternalRepresentation(NULL, string, kCFStringEncodingASCII, 0);
    CFErrorRef error = NULL;
    CFDataRef out = NULL;
    SecTransformRef decoder = SecDecodeTransformCreate(kSecBase64Encoding, &error);
    if (decoder) {
        SecTransformSetAttribute(decoder, kSecTransformInputAttributeName, in, &error);
        out = SecTransformExecute(decoder, &error);
        CFRelease(decoder);
    }
    CFRelease(in);
    CFRelease(string);
    return out;
}

static bool string_is(CFTypeRef value, const char* expected) {
    if (!value || CFGetTypeID(value) != CFStringGetTypeID())
        return false;
    CFStringRef wanted = CFStringCreateWithCString(NULL, expected, kCFStringEncodingUTF8);
    bool equal = CFEqual(value, wanted);
    CFRelease(wanted);
    return equal;
}

int main(void) {
    void* lib = dlopen("/usr/lib/libmis.dylib", RTLD_NOW);
    if (!lib) {
        fprintf(stderr, "FAIL: cannot load libmis: %s\n", dlerror());
        return 1;
    }
    create_fn create = (create_fn)dlsym(lib, "MISProfileCreateWithData");
    get_key_fn get_value = (get_key_fn)dlsym(lib, "MISProfileGetValue");
    CFDataRef (*data_rep)(void*) = (CFDataRef(*)(void*))dlsym(lib, "MISProfileCreateDataRepresentation");
    get_fn name = (get_fn)dlsym(lib, "MISProvisioningProfileGetName");
    get_fn uuid = (get_fn)dlsym(lib, "MISProvisioningProfileGetUUID");
    get_fn created = (get_fn)dlsym(lib, "MISProvisioningProfileGetCreationDate");
    get_fn expires = (get_fn)dlsym(lib, "MISProvisioningProfileGetExpirationDate");
    get_fn devices = (get_fn)dlsym(lib, "MISProvisioningProfileGetProvisionedDevices");
    get_fn certificates = (get_fn)dlsym(lib, "MISProvisioningProfileGetDeveloperCertificates");
    get_fn entitlements = (get_fn)dlsym(lib, "MISProvisioningProfileGetEntitlements");
    get_fn prefixes = (get_fn)dlsym(lib, "MISProvisioningProfileCopyApplicationIdentifierPrefixes");
    bool_fn all_devices = (bool_fn)dlsym(lib, "MISProvisioningProfileProvisionsAllDevices");
    bool_fn local = (bool_fn)dlsym(lib, "MISProvisioningProfileIsForLocalProvisioning");
    bool_fn internal = (bool_fn)dlsym(lib, "MISProvisioningProfileIsAppleInternalProfile");
    if (!create || !get_value || !data_rep || !name || !uuid || !created || !expires || !devices || !certificates || !entitlements ||
        !prefixes || !all_devices || !local || !internal) {
        fprintf(stderr, "FAIL: a function of libmis is missing\n");
        return 1;
    }

    CFDataRef message = decode_base64(kProfileB64);
    CHECK(message && CFDataGetLength(message) > 100, "decode the fixture");
    void* profile = create(NULL, message);
    CHECK(profile != NULL, "create a profile from the CMS message");
    if (!profile)
        return 1;
    CHECK(CFGetTypeID(profile) != CFDictionaryGetTypeID() && CFGetTypeID(profile) != CFDataGetTypeID(), "the profile is an object of its own type");

    CHECK(string_is(name(profile), "Test profile"), "name");
    CHECK(string_is(uuid(profile), "11111111-2222-3333-4444-555555555555"), "uuid");
    CHECK(string_is(get_value(profile, CFSTR("Name")), "Test profile"), "GetValue Name");
    CHECK(string_is(get_value(profile, CFSTR("AppIDName")), "Test App"), "GetValue AppIDName");
    CHECK(get_value(profile, CFSTR("NoSuchKey")) == NULL, "GetValue of a key that is not there");
    CHECK(get_value(NULL, CFSTR("Name")) == NULL, "GetValue of no profile");

    CFDateRef creation = (CFDateRef)created(profile), expiry = (CFDateRef)expires(profile);
    CHECK(creation && CFGetTypeID(creation) == CFDateGetTypeID(), "creation date type");
    CHECK(expiry && CFGetTypeID(expiry) == CFDateGetTypeID(), "expiration date type");
    if (creation && expiry) {
        // 2026-01-02T03:04:05Z and one year later
        CFGregorianDate date = CFAbsoluteTimeGetGregorianDate(CFDateGetAbsoluteTime(creation), CFTimeZoneCreateWithTimeIntervalFromGMT(NULL, 0));
        CHECK(date.year == 2026 && date.month == 1 && date.day == 2 && date.hour == 3 && date.minute == 4, "creation date value");
        CHECK(CFDateGetAbsoluteTime(expiry) > CFDateGetAbsoluteTime(creation), "expiration after creation");
    }

    CFArrayRef device_list = (CFArrayRef)devices(profile);
    CHECK(device_list && CFArrayGetCount(device_list) == 1, "provisioned devices");
    CFArrayRef certificate_list = (CFArrayRef)certificates(profile);
    CHECK(certificate_list && CFArrayGetCount(certificate_list) == 1 && CFGetTypeID(CFArrayGetValueAtIndex(certificate_list, 0)) == CFDataGetTypeID(),
        "developer certificates are data");
    CFDictionaryRef rights = (CFDictionaryRef)entitlements(profile);
    CHECK(rights && CFDictionaryGetValue(rights, CFSTR("get-task-allow")) == kCFBooleanTrue, "entitlements");
    CFArrayRef team_prefixes = (CFArrayRef)prefixes(profile);
    CHECK(team_prefixes && CFArrayGetCount(team_prefixes) == 1 && string_is(CFArrayGetValueAtIndex(team_prefixes, 0), "TEAM123456"),
        "application identifier prefixes");
    if (team_prefixes)
        CFRelease(team_prefixes);    // a Copy function: the caller owns the result

    CHECK(!all_devices(profile), "does not provision all devices");
    CHECK(!local(profile), "not for local provisioning");
    CHECK(!internal(profile), "not an internal profile");

    CFDataRef rep = data_rep(profile);
    CHECK(rep && CFEqual(rep, message), "the data representation is the message");
    if (rep)
        CFRelease(rep);

    // Negative cases
    CHECK(create(NULL, NULL) == NULL, "no data");
    CFDataRef garbage = CFDataCreate(NULL, (const UInt8*)"not a CMS message", 17);
    CHECK(create(NULL, garbage) == NULL, "data that is not a CMS message");
    CFRelease(garbage);
    CFDataRef truncated = CFDataCreate(NULL, CFDataGetBytePtr(message), 40);
    CHECK(create(NULL, truncated) == NULL, "a truncated message");
    CFRelease(truncated);

    CFRelease(profile);
    CFRelease(message);
    if (failures)
        return 1;
    printf("PASS: mis-provisioning-profile\n");
    return 0;
}
