// Quartz must give kC3DIOSceneSourceTriggerOptionsForRealtimeViewer (it re-exports SceneKit), and the value must be
// usable as a dictionary key. Looked up through the handle of Quartz, as the link editor here cannot follow the
// re-exports of Quartz for a test that links it.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
    @autoreleasepool {
        void *quartz = dlopen("/System/Library/Frameworks/Quartz.framework/Quartz", RTLD_NOW | RTLD_LOCAL);
        NSString *const *symbol = quartz != NULL
            ? (NSString *const *) dlsym(quartz, "kC3DIOSceneSourceTriggerOptionsForRealtimeViewer") : NULL;
        NSString *key = symbol != NULL ? *symbol : nil;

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
