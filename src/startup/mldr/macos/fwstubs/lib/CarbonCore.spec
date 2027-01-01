# CarbonCore (inside CoreServices, re-exported there): Handle and FSRef calls of MacWorkspace.m (ClassicIconForPath, openURLsWithParameters); loud.
library CarbonCore
install /System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/CarbonCore.framework/Versions/A/CarbonCore
version 1.0.0 1.0.0
claim ^(GetHandleSize|DisposeHandle|FSRefMakePath)$
