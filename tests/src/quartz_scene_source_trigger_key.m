// A program that links Quartz alone must get kC3DIOSceneSourceTriggerOptionsForRealtimeViewer from it, and the
// value must be usable as a dictionary key.
#import <Foundation/Foundation.h>
#include <stdio.h>

extern NSString *const kC3DIOSceneSourceTriggerOptionsForRealtimeViewer;

int main(void)
{
    @autoreleasepool {
        NSString *key = kC3DIOSceneSourceTriggerOptionsForRealtimeViewer;

        if (![key isKindOfClass: [NSString class]] || [key length] == 0) {
            puts("FAIL: the key is not a non-empty string");
            return 1;
        }
        NSDictionary *options = [NSDictionary dictionaryWithObject: [NSNumber numberWithBool: YES] forKey: key];
        if (![[options objectForKey: key] boolValue]) {
            puts("FAIL: the key does not work in a dictionary");
            return 1;
        }
        puts("PASS");
    }
    return 0;
}
