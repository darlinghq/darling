/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <TargetConditionals.h>
#if defined(DARLING_WEBKIT_UIKIT) || TARGET_OS_MACCATALYST || TARGET_OS_IPHONE
#import <UIKit/NSAttributedString.h>
#else
#import <AppKit/NSAttributedString.h>
#endif

NS_ASSUME_NONNULL_BEGIN

extern NSAttributedStringDocumentReadingOptionKey const NSReadAccessURLDocumentOption API_AVAILABLE(macos(10.15), ios(13.0));

#if __BLOCKS__
typedef void (^NSAttributedStringCompletionHandler)(NSAttributedString * _Nullable,
    NSDictionary<NSAttributedStringDocumentAttributeKey, id> * _Nullable, NSError * _Nullable)
    API_AVAILABLE(macos(10.15), ios(13.0));

@interface NSAttributedString (NSAttributedStringWebKitAdditions)
+ (void)loadFromHTMLWithRequest:(NSURLRequest *)request options:(NSDictionary<NSAttributedStringDocumentReadingOptionKey, id> *)options completionHandler:(NSAttributedStringCompletionHandler)completionHandler API_AVAILABLE(macos(10.15), ios(13.0));
+ (void)loadFromHTMLWithFileURL:(NSURL *)fileURL options:(NSDictionary<NSAttributedStringDocumentReadingOptionKey, id> *)options completionHandler:(NSAttributedStringCompletionHandler)completionHandler API_AVAILABLE(macos(10.15), ios(13.0));
+ (void)loadFromHTMLWithString:(NSString *)string options:(NSDictionary<NSAttributedStringDocumentReadingOptionKey, id> *)options completionHandler:(NSAttributedStringCompletionHandler)completionHandler API_AVAILABLE(macos(10.15), ios(13.0));
+ (void)loadFromHTMLWithData:(NSData *)data options:(NSDictionary<NSAttributedStringDocumentReadingOptionKey, id> *)options completionHandler:(NSAttributedStringCompletionHandler)completionHandler API_AVAILABLE(macos(10.15), ios(13.0));
@end
#endif

NS_ASSUME_NONNULL_END
