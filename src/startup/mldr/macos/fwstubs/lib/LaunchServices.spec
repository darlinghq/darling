# LaunchServices, as a part of CoreServices. LSRegisterURL is the only function that answers, and it answers with an error: there is no launchservicesd (real/ls_answer.c).
# The others end the program with their name.
library LaunchServices
install /System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/LaunchServices.framework/Versions/A/LaunchServices
version 1.0.0 1.0.0
source ../real/ls_answer.c
real LSRegisterURL
func LSCopyApplicationURLsForBundleIdentifier LSCopyApplicationURLsForURL LSCopyDefaultApplicationURLForContentType LSCopyDefaultApplicationURLForURL LSFindApplicationForInfo LSGetApplicationForURL LSOpenApplication LSOpenFromURLSpec LSOpenURLsWithRole LSSetDefaultHandlerForURLScheme LSSetDefaultRoleHandlerForContentType
# The UTI functions and constants AppKit names (NSBitmapImageRep.m, MacWorkspace.m, NSPasteboard): loud; the kUTType keys are CFString constants in the real library,
# here stand-in objects that end the program with their name when anything is sent to them (see IOSurface.spec).
objc
rule object ^_?k(LS|UTTag)
func UTTypeConformsTo UTTypeCopyAllTagsWithClass UTTypeCopyDeclaration UTTypeCopyDescription UTTypeCopyPreferredTagWithClass UTTypeCreateAllIdentifiersForTag UTTypeCreatePreferredIdentifierForTag
object kUTTypeApplication kUTTypeArchive kUTTypeAudio kUTTypeDirectory kUTTypeDiskImage kUTTypeImage kUTTypeMovie kUTTypeText kUTTypeVolume
claim ^_?(LS[A-Z]|kLS|kUTTag)
