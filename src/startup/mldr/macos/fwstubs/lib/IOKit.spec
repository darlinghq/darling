# IOKit for a guest without an IOKit service (real/iokit.c): matching dictionaries are real (IOServiceMatching: IOProviderClass, IOServiceNameMatching: IONameMatch),
# nothing is found (GetMatchingService 0, GetMatchingServices 0 with iterator 0 as on macOS, a NULL dictionary kIOReturnBadArgument, both take over the dictionary; IOIteratorNext 0; IOObjectRelease and
# Retain succeed), notification ports and opens fail honestly, properties are NULL. Callers: CoreGraphics only, see the source. Every other name ends the program
# with its name. kIOMasterPortDefault is the port number 0 (a value, as in IOKit's own header). IOKit links CoreFoundation.
library IOKit
install /System/Library/Frameworks/IOKit.framework/Versions/A/IOKit
# version: Darling's tree sets none for IOKit (external/IOKitUser has no CMake or Xcode version); 275.0.0 is kept as a current version no lower than what a program linked against the system IOKit would record (dyld3 enforces it, MachOFile.h enforceCompatVersion); the number is not from a file.
version 275.0.0 1.0.0
source ../real/iokit.c
link CoreFoundation
real IOServiceMatching IOServiceNameMatching IOServiceGetMatchingService IOServiceGetMatchingServices IOServiceAddMatchingNotification IONotificationPortCreate IONotificationPortDestroy IONotificationPortGetRunLoopSource IOIteratorNext IOObjectRelease IOObjectRetain IOServiceOpen IOServiceClose IOConnectCallStructMethod IORegistryEntryCreateCFProperty IODisplayCreateInfoDictionary
value kIOMasterPortDefault=0
rule object ^kIOSurface
rule data ^k[A-Z]
claim ^_?k?IO[A-Z]
