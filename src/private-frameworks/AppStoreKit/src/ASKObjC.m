#import <Foundation/Foundation.h>
#include <dispatch/dispatch.h>
#include <objc/runtime.h>

// The notification name and the build types are our own strings.
#define ASK_STUB_ONCE() do { static dispatch_once_t once; dispatch_once(&once, ^{ \
    fprintf(stderr, "AppStoreKit: %s is a stub in Darling and does nothing.\n", __func__); }); } while (0)

@interface ASKCommerceAccountChangeNotifier : NSObject
@end
@implementation ASKCommerceAccountChangeNotifier
@end

@interface ASKLoadAvatarResourceOperation : NSObject
@end
@implementation ASKLoadAvatarResourceOperation
@end

@interface ASKRebootstrapCoordinator : NSObject
+ (instancetype)sharedCoordinator;
- (void)registerAppBootstrapHandler:(id)handler;
@end
@implementation ASKRebootstrapCoordinator
+ (instancetype)sharedCoordinator {
    static ASKRebootstrapCoordinator *shared;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ shared = [[self alloc] init]; });
    return shared;
}
- (void)registerAppBootstrapHandler:(id)handler {
    (void)handler;
    ASK_STUB_ONCE();
}
@end

NSString * const ASKCommerceAccountDidChangeNotification = @"ASKCommerceAccountDidChangeNotification";

// Build types. The current one is none of the three named ones.
NSString * const ASKBuildTypeInternal = @"ASKBuildTypeInternal";
NSString * const ASKBuildTypeDebug = @"ASKBuildTypeDebug";
NSString * const ASKBuildTypeConvergence = @"ASKBuildTypeConvergence";

NSString * ASKBuildTypeGetCurrent(void) { return @"darling-release"; }
BOOL ASKBuildTypeIsAnyOf(id buildType, id types) { (void)buildType; (void)types; ASK_STUB_ONCE(); return NO; }
BOOL ASKBuildTypeIsPerformanceTesting(void) { ASK_STUB_ONCE(); return NO; }

// Commerce dialog helpers: no interactive store dialogs in Darling.
id ASKCommerceCreateDialogContext(void) {
    ASK_STUB_ONCE();
    Class ctxCls = objc_getClass("CKDialogContext");
    return ctxCls ? [[[ctxCls alloc] init] autorelease] : [[[NSObject alloc] init] autorelease];
}
void ASKCommerceConfigureDialogsWithWindow(id context, id window) { (void)context; (void)window; ASK_STUB_ONCE(); }
