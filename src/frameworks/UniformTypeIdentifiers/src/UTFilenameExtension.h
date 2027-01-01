// The rule both path categories share. Test: tests/src/uttype_filename_extensions.m.
#import <Foundation/Foundation.h>

@class UTType;

// What to append to a name ending in `existing` for a file of `type`; nil when the name may stay as it is.
__attribute__((visibility("hidden"))) NSString *UTExtensionToAppend(NSString *existing, UTType *type);
