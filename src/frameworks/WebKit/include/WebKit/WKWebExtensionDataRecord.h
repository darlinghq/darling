/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <TargetConditionals.h>


NS_ASSUME_NONNULL_BEGIN

typedef NSString *WKWebExtensionDataType NS_TYPED_ENUM API_AVAILABLE(macos(15.4), ios(18.4), visionos(2.4));

extern WKWebExtensionDataType const WKWebExtensionDataTypeLocal API_AVAILABLE(macos(15.4), ios(18.4), visionos(2.4));
extern WKWebExtensionDataType const WKWebExtensionDataTypeSession API_AVAILABLE(macos(15.4), ios(18.4), visionos(2.4));
extern WKWebExtensionDataType const WKWebExtensionDataTypeSynchronized API_AVAILABLE(macos(15.4), ios(18.4), visionos(2.4));

API_AVAILABLE(macos(15.4), ios(18.4), visionos(2.4))
@interface WKWebExtensionDataRecord : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic, readonly, copy) NSString *displayName;
@property (nonatomic, readonly, copy) NSString *uniqueIdentifier;
@property (nonatomic, readonly, copy) NSSet<WKWebExtensionDataType> *containedDataTypes;
@property (nonatomic, readonly, copy) NSArray<NSError *> *errors;
@property (nonatomic, readonly) NSUInteger totalSizeInBytes;
- (NSUInteger)sizeInBytesOfTypes:(NSSet<WKWebExtensionDataType> *)dataTypes;
@end

NS_ASSUME_NONNULL_END
