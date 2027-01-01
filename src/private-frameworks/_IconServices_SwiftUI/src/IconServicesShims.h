#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@interface ISImageDescriptor : NSObject
@end

@interface ISIcon : NSObject
- (nullable CGImageRef)CGImageForDescriptor:(ISImageDescriptor *)descriptor CF_RETURNS_NOT_RETAINED NS_SWIFT_NAME(cgImage(forDescriptor:));
@end

NS_ASSUME_NONNULL_END
