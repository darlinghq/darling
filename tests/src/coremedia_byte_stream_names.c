// CFLAGS: -framework CoreFoundation -framework CoreMedia
// Private CoreMedia byte stream names that programs link to.
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>

extern const CFStringRef kCMByteStreamNotification_AvailableLengthChanged;
extern const CFStringRef kCMByteStreamProperty_AvailableLength;
extern const CFStringRef kCMByteStreamProperty_EntireLength;
extern const CFStringRef kCMByteStreamProperty_EntireLengthAvailableOnDemand;
extern const CFStringRef kCMByteStreamProperty_ThroughputStatistics;
extern const CFStringRef kCMByteStreamProperty_URL;
extern const CFStringRef kCMByteStreamThroughputStatisticsKey_AverageReadBytesPerSecond;

int main(void) {
    const CFStringRef names[] = {
        kCMByteStreamNotification_AvailableLengthChanged,
        kCMByteStreamProperty_AvailableLength,
        kCMByteStreamProperty_EntireLength,
        kCMByteStreamProperty_EntireLengthAvailableOnDemand,
        kCMByteStreamProperty_ThroughputStatistics,
        kCMByteStreamProperty_URL,
        kCMByteStreamThroughputStatisticsKey_AverageReadBytesPerSecond,
    };
    const size_t count = sizeof(names) / sizeof(names[0]);
    for (size_t i = 0; i < count; i++) {
        for (size_t j = 0; j < i; j++) {
            if (!names[i] || !names[j] || CFEqual(names[i], names[j])) {
                fprintf(stderr, "FAIL: byte stream names %zu and %zu\n", j, i);
                return 1;
            }
        }
    }
    if (!CFEqual(kCMByteStreamNotification_AvailableLengthChanged, CFSTR("AvailableLengthChanged"))) {
        fputs("FAIL: the notification name differs\n", stderr);
        return 1;
    }
    puts("PASS");
    return 0;
}
