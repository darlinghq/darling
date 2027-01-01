# IOSurface: link-only. CoreGraphics uses it for display streams and IOSurface contexts only. Functions end the program with their name; the kIOSurface* keys are CFString
# constants in the real library. Here they are stand-in objects (an own class each) that end the program with their name when anything is sent to them, so CFRelease or
# CFEqual on one stops loudly. A real CFString (built once CoreFoundation is linkable, IOSurface depends on it and not the other way round) is a follow-up.
library IOSurface
install /System/Library/Frameworks/IOSurface.framework/Versions/A/IOSurface
version 1.0.0 1.0.0
objc
rule object ^k[A-Z]
claim ^_?k?IOSurface
