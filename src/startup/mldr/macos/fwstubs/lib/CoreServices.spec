# The umbrella CoreServices: re-exports its parts at Darling's paths (AE, LaunchServices, CarbonCore). The other parts (Metadata, OSServices, SearchKit, ...) are not here; a symbol
# that a library asks of CoreServices and that no part has is a missing symbol, found by undef_report.py or by the loader.
library CoreServices
install /System/Library/Frameworks/CoreServices.framework/Versions/A/CoreServices
version 1239.200.12 1.0.0
reexport AE LaunchServices CarbonCore
