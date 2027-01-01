// CFLAGS: -framework Foundation -framework CoreBluetooth
#import <CoreBluetooth/CoreBluetooth.h>
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;

static void expect_const(NSString *actual, NSString *expected, const char *label)
{
    BOOL isString = actual != nil && [actual isKindOfClass:[NSString class]];
    BOOL ok = isString && [actual isEqualToString:expected];
    if (ok) {
        printf("PASS: %s\n", label);
    } else {
        const char *got = isString ? [actual UTF8String] : (actual ? "<non-NSString>" : "<nil>");
        printf("FAIL: %s (got %s)\n", label, got ? got : "<null-utf8>");
        g_failures++;
    }
}

#if __LP64__
static void expect_ok(BOOL cond, const char *label)
{
    if (cond) {
        printf("PASS: %s\n", label);
    } else {
        printf("FAIL: %s\n", label);
        g_failures++;
    }
}
#endif

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

    expect_const(CBCentralManagerScanOptionActive, @"kCBScanOptionActiveScan",
                 "CBCentralManagerScanOptionActive value");
    expect_const(CBCentralManagerScanOptionScanInterval, @"kCBScanOptionScanInterval",
                 "CBCentralManagerScanOptionScanInterval value");
    expect_const(CBCentralManagerScanOptionScanWindow, @"kCBScanOptionScanWindow",
                 "CBCentralManagerScanOptionScanWindow value");
    expect_const(CBManagerIsPrivilegedDaemonKey, @"kCBMsgArgIsPrivilegedDaemon",
                 "CBManagerIsPrivilegedDaemonKey value");
    expect_const(CBUUIDHumanInterfaceDeviceServiceString, @"1812",
                 "CBUUIDHumanInterfaceDeviceServiceString value");

#if __LP64__
    CBUUID *hid = [CBUUID UUIDWithString:CBUUIDHumanInterfaceDeviceServiceString];
    CBUUID *hidFull = [CBUUID UUIDWithString:@"00001812-0000-1000-8000-00805F9B34FB"];
    NSData *hidData = [hid data];
    const unsigned char expectedBytes[2] = { 0x18, 0x12 };

    expect_ok(hid != nil, "CBUUID from CBUUIDHumanInterfaceDeviceServiceString non-nil");
    expect_ok([[hid UUIDString] isEqualToString:@"1812"], "HID CBUUID UUIDString is 1812");
    expect_ok(hidData != nil && [hidData length] == 2 &&
              memcmp([hidData bytes], expectedBytes, 2) == 0,
              "HID CBUUID data is {0x18, 0x12}");
    expect_ok(hidFull != nil && [hid isEqual:hidFull],
              "HID 16-bit CBUUID equals canonical 128-bit UUID");
#endif

    [pool drain];

    if (g_failures != 0) {
        printf("FAILED (%d)\n", g_failures);
        return 1;
    }
    printf("ALL PASSED\n");
    return 0;
}
