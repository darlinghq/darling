# CoreImage: link-only (NSImage/NSColor CI bridges, AppKit refers to CIColor CIContext CIImage). Not on the window path.
library CoreImage
install /System/Library/Frameworks/CoreImage.framework/Versions/A/CoreImage
version 1.0.0 1.0.0
objc
claim ^CI[A-Z]
