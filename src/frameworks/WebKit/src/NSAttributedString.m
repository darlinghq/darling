/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <WebKit/NSAttributedString.h>
#import <WebKit/WKError.h>

NSAttributedStringDocumentReadingOptionKey const NSReadAccessURLDocumentOption = @"ReadAccessURL";

#if __BLOCKS__

// Rendering is required to convert HTML into styled text.
static void completeUnavailable(NSAttributedStringCompletionHandler handler) API_AVAILABLE(macos(10.15), ios(13.0));

static void completeUnavailable(NSAttributedStringCompletionHandler handler) {
    if (handler) {
        dispatch_async(dispatch_get_main_queue(), ^{
            NSError *error = [NSError errorWithDomain:WKErrorDomain
                code:WKErrorAttributedStringContentFailedToLoad userInfo:nil];
            handler(nil, nil, error);
        });
    }
}

@implementation NSAttributedString (NSAttributedStringWebKitAdditions)

+ (void)loadFromHTMLWithRequest:(NSURLRequest *)request options:(NSDictionary *)options completionHandler:(NSAttributedStringCompletionHandler)handler {
    completeUnavailable(handler);
}

+ (void)loadFromHTMLWithFileURL:(NSURL *)fileURL options:(NSDictionary *)options completionHandler:(NSAttributedStringCompletionHandler)handler {
    completeUnavailable(handler);
}

+ (void)loadFromHTMLWithString:(NSString *)string options:(NSDictionary *)options completionHandler:(NSAttributedStringCompletionHandler)handler {
    completeUnavailable(handler);
}

+ (void)loadFromHTMLWithData:(NSData *)data options:(NSDictionary *)options completionHandler:(NSAttributedStringCompletionHandler)handler {
    completeUnavailable(handler);
}

@end

#endif
