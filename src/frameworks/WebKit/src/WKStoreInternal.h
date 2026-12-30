/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <WebKit/WKContentRuleList.h>
#import <WebKit/WKHTTPCookieStore.h>
#import <WebKit/WKWebsiteDataRecord.h>
#import <WebKit/WKWebsiteDataStore.h>

// The persistent stores of an application are its own, as with ~/Library/WebKit/<application> on macOS.
static inline NSURL *WKApplicationLibraryDirectory(void) {
    NSString *application = [[[NSBundle mainBundle] bundleIdentifier] lastPathComponent];
    if (![application length] || [application isEqualToString:@"."] || [application isEqualToString:@".."]) {
        application = [[NSProcessInfo processInfo] processName];
    }
    NSURL *library = [[[NSFileManager defaultManager] URLsForDirectory:NSLibraryDirectory
        inDomains:NSUserDomainMask] firstObject];
    NSURL *webKit = [library URLByAppendingPathComponent:@"WebKit" isDirectory:YES];
    return [webKit URLByAppendingPathComponent:application isDirectory:YES];
}

@interface WKContentRuleList ()
- (instancetype)_initWithIdentifier:(NSString *)identifier;
@end

@interface WKHTTPCookieStore ()
- (instancetype)_initWithFileURL:(NSURL *)fileURL;
- (void)_forgetFile;
- (NSArray<NSHTTPCookie *> *)_cookies;
- (void)_removeCookiesForDomains:(NSSet<NSString *> *)domains;
- (void)_removeCookiesModifiedSince:(NSDate *)date;
@end

@interface WKWebsiteDataRecord ()
- (instancetype)_initWithDisplayName:(NSString *)name types:(NSSet<NSString *> *)types cookieDomains:(NSSet<NSString *> *)domains;
@property (nonatomic, readonly) NSSet<NSString *> *cookieDomains;
@end


@interface WKWebsiteDataStore ()
- (NSUUID *)_runnerDataStoreIdentifier;
@end
