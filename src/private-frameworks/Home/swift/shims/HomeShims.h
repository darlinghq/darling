// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The Objective-C types that the Swift names of Home, HomeUI and HomeAccessoryControlUI mention.
// Our own declarations, from those names. The classes are in the frameworks that each build links.
#import <Foundation/Foundation.h>

@interface NAFuture<__covariant ResultType> : NSObject
@end

@protocol HFAccessoryRepresentable
@end

@interface HFActionBuilder : NSObject
@end
@interface HFActionSetBuilder : NSObject
@end
@interface HFAccessoryTypeGroup : NSObject
@end
typedef NSString *HFHomeAppTabIdentifier NS_TYPED_ENUM;

@interface HMHome : NSObject
@end
@interface HMRoom : NSObject
@end
@interface HMService : NSObject
@end

@interface UIImage : NSObject
@end
@interface UINavigationBar : NSObject
@end
@interface UIViewController : NSObject
@end

// Defined in HomeUI's own Objective-C part; its real superclasses do not matter to these declarations.
@interface HUItemCollectionViewController : UIViewController
@end
