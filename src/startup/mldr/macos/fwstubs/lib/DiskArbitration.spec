# DiskArbitration: link-only (NSWorkspaceVolumeEvents.m, MacWorkspace.m). Functions abort, k names are stand-in objects.
library DiskArbitration
install /System/Library/Frameworks/DiskArbitration.framework/Versions/A/DiskArbitration
version 1.0.0 1.0.0
objc
rule object ^k[A-Z]
claim ^(DA[A-Z]|kDA)
