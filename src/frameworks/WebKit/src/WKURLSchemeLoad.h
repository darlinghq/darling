/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <WebKit/WKURLSchemeTask.h>

@protocol WKURLSchemeLoadClient <NSObject>
- (void)didReceiveResponse:(NSURLResponse *)response;
- (void)didReceiveData:(NSData *)data;
- (void)didFinish;
- (void)didFailWithError:(NSError *)error;
@end

@interface WKURLSchemeTaskImpl : NSObject <WKURLSchemeTask>
- (instancetype)initWithRequest:(NSURLRequest *)request client:(id<WKURLSchemeLoadClient>)client;
// Ends delivery before the handler is told to stop the task.
- (void)cancel;
@end
