#import <Foundation/NSObject.h>
#include <mach/message.h>

@class NSString, NSURL, NSError, NSBundle, LSApplicationRecord;

@interface _LSQueryResult : NSObject <NSCopying, NSSecureCoding>
@end

@interface LSResourceProxy : _LSQueryResult
@property (nonatomic, copy, readonly) NSString *localizedName;
@end

@interface LSBundleProxy : LSResourceProxy {
    NSURL *_bundleURL;
}
+ (instancetype)bundleProxyWithAuditToken:(audit_token_t)auditToken error:(NSError **)outError;
+ (instancetype)bundleProxyForCurrentProcess;
@property (nonatomic, readonly) NSString *bundleIdentifier;
@property (nonatomic, readonly) NSURL *bundleURL;
@property (nonatomic, readonly) NSString *bundleType;
@property (nonatomic, readonly) NSString *bundleVersion;
@property (nonatomic, readonly) NSString *bundleExecutable;
@property (nonatomic, readonly) NSString *canonicalExecutablePath;
@property (nonatomic, readonly) NSString *localizedShortName;
- (NSBundle *)_bundle;
@end

@interface LSApplicationProxy : LSBundleProxy
@property (nonatomic, readonly) NSString *applicationIdentifier;
@property (nonatomic, readonly) NSString *applicationType;
@property (nonatomic, readonly) NSString *shortVersionString;
@property (nonatomic, readonly) LSApplicationRecord *correspondingApplicationRecord;
@property (nonatomic, readonly, getter=isInstalled) BOOL installed;
@end
