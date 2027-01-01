// Old OSAKit error dictionary names: each must equal its "Key" counterpart, and a
// failing script's error dictionary must be readable through the old names.
// Link with -framework OSAKit -framework Foundation.
#import <Foundation/Foundation.h>
#import <OSAKit/OSAKit.h>
#include <stdio.h>

int main(void) {
    int failures = 0;

    @autoreleasepool {
        struct {
            const char *name;
            NSString *value;
            NSString *key;
        } checks[] = {
            { "OSAScriptErrorMessage", OSAScriptErrorMessage, OSAScriptErrorMessageKey },
            { "OSAScriptErrorNumber", OSAScriptErrorNumber, OSAScriptErrorNumberKey },
            { "OSAScriptErrorAppName", OSAScriptErrorAppName, OSAScriptErrorAppNameKey },
            { "OSAScriptErrorBriefMessage", OSAScriptErrorBriefMessage, OSAScriptErrorBriefMessageKey },
            { "OSAScriptErrorRange", OSAScriptErrorRange, OSAScriptErrorRangeKey },
        };

        for (size_t i = 0; i < sizeof(checks) / sizeof(checks[0]); i++) {
            if (![checks[i].value isEqualToString:checks[i].key]) {
                printf("FAIL: %s does not equal %sKey\n", checks[i].name, checks[i].name);
                failures++;
            }
        }

        // "this is not a script" fails to compile with or without an AppleScript engine.
        OSAScript *script = [[[OSAScript alloc] initWithSource:@"this is not a script ("] autorelease];
        NSDictionary *errorInfo = nil;
        if ([script compileAndReturnError:&errorInfo]) {
            printf("FAIL: compiling an invalid script succeeded\n");
            failures++;
        } else if (![[errorInfo objectForKey:OSAScriptErrorNumber] isKindOfClass:[NSNumber class]]) {
            printf("FAIL: the error dictionary has no NSNumber under OSAScriptErrorNumber\n");
            failures++;
        }
    }

    if (failures == 0)
        printf("PASS: osakit-legacy-error-keys-7c1e\n");
    return failures != 0;
}
