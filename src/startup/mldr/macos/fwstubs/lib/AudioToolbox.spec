# AudioToolbox and CoreAudio names (NSSound.m): link-only, all abort.
library AudioToolbox
install /System/Library/Frameworks/AudioToolbox.framework/Versions/A/AudioToolbox
# version: Darling's frameworks/dev-stubs/AudioToolbox/CMakeLists.txt sets 1.0.0; 492.0.0 is kept for the same reason as in IOKit.spec (not from a file).
version 492.0.0 1.0.0
objc
rule data ^kAudio
loadonly
claim ^(Audio[A-Z]|AU[A-Z]|ExtAudio|kAudio|NewAU|DisposeAU|CAF)
