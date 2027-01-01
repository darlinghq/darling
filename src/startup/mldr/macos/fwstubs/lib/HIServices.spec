# HIServices, as a part of ApplicationServices (Darling's layout). The five Process Manager functions that HIToolbox's menu commands call are real for the one
# process there is (real/procmgr.c); on the window path HIToolbox does not call them. Nothing else of HIServices is here.
library HIServices
install /System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/HIServices.framework/Versions/A/HIServices
version 628.0.0 1.0.0
source ../real/procmgr.c
real GetCurrentProcess GetNextProcess SameProcess IsProcessVisible ShowHideProcess
claim ^(GetIconRefFromIconFamilyPtr|IconRefToIconFamily|ReleaseIconRef)$
