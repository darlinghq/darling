# PrintCore (inside ApplicationServices, re-exported there): the PM* calls of NSPrintInfo/NSPrintOperation; not on the window path.
library PrintCore
install /System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/PrintCore.framework/Versions/A/PrintCore
version 1.0.0 1.0.0
claim ^PM[A-Z]
