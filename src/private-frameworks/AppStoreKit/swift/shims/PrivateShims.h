// Copyright (C) 2026 Lubos Dolezel
//
// Types of other frameworks that the Swift names of AppStoreKit mention and that no header of Darling gives Swift.
// Only the names are known.
#import <Foundation/Foundation.h>
__attribute__((objc_runtime_visible))
@interface AMSAuthenticateRequest : NSObject
@end
__attribute__((objc_runtime_visible))
@interface AMSAuthenticateResult : NSObject
@end
__attribute__((objc_runtime_visible))
@interface AMSDialogRequest : NSObject
@end
__attribute__((objc_runtime_visible))
@interface AMSDialogResult : NSObject
@end
__attribute__((objc_runtime_visible))
@interface AMSFamilyMember : NSObject
@end
__attribute__((objc_runtime_visible))
@interface AMSFeatureFlag : NSObject
@end
@protocol AMSMediaTokenServiceProtocol
@end
__attribute__((objc_runtime_visible))
@interface AMSPromise<__covariant T0> : NSObject
@end
@protocol AMSUIDynamicContentViewProtocol
@end
__attribute__((objc_runtime_visible))
@interface AMSURLResult : NSObject
@end
__attribute__((objc_runtime_visible))
@interface AMSURLSession : NSObject
@end
__attribute__((objc_runtime_visible))
@interface ASDSubscriptionEntitlements : NSObject
@end
typedef NS_ENUM(NSInteger, LPImageType) { LPImageTypeUnknown };
// The GameKit players. Swift has no module for GameKit in Darling, whose headers are not modular.
__attribute__((objc_runtime_visible))
@interface GKPlayer : NSObject
@end
__attribute__((objc_runtime_visible))
@interface GKLocalPlayer : GKPlayer
@end
