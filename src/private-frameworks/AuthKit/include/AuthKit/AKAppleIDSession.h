/*
This file is part of Darling.

Copyright (C) 2017 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <Foundation/Foundation.h>

// The Apple ID context of an NSURLSession: a session whose configuration has one asks it for header fields before it sends
// a request, and shows it the responses that have one of the relevant status codes.
@interface AKAppleIDSession : NSObject <NSCopying, NSSecureCoding>
{
    NSString *_identifier;
}

- (id)initWithIdentifier:(NSString *)identifier;

- (NSSet *)relevantHTTPStatusCodes;
- (NSDictionary *)appleIDHeadersForRequest:(NSURLRequest *)request;

// The response is nil before a request is sent. The handler may be called on any thread.
- (void)URLSession:(NSURLSession *)session
                            task:(NSURLSessionTask *)task
    getAppleIDHeadersForResponse:(NSHTTPURLResponse *)response
               completionHandler:(void (^)(BOOL, NSDictionary *))completionHandler;
- (void)URLSession:(NSURLSession *)session
                                     task:(NSURLSessionTask *)task
    getAppleIDRequestOrHeadersForResponse:(NSHTTPURLResponse *)response
                        completionHandler:(void (^)(BOOL, NSDictionary *, NSURLRequest *))completionHandler;

@end
