// Fail-loud helper for selectors whose behaviour is not known: logs once per selector, callers return nil/0/NO.
#import <Foundation/Foundation.h>
#import <objc/runtime.h>

#define CALC_UNIMPLEMENTED() CalculateLogUnimplemented(self, _cmd)

static inline void CalculateLogUnimplemented(id self, SEL cmd) {
    static NSMutableSet *seen;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ seen = [[NSMutableSet alloc] init]; });
    BOOL isClass = class_isMetaClass(object_getClass(self));
    NSString *key = [NSString stringWithFormat:@"%c[%s %s]", isClass ? '+' : '-',
                     class_getName(isClass ? (Class)self : object_getClass(self)), sel_getName(cmd)];
    @synchronized (seen) {
        if ([seen containsObject:key]) return;
        [seen addObject:key];
    }
    fprintf(stderr, "Calculate: %s is not implemented\n", key.UTF8String);
}
