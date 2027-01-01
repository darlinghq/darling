/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

#import "DAITransport.h"

/*
 Apple's account services ("GrandSlam"), as far as they are needed to create a machine identity and to sign in.

 Sources: the client in isideload (https://github.com/nab138/isideload, MIT licence), from which the protocol was learned;
 this is an independent implementation. The addresses of the services come from a list that Apple publishes at a fixed
 address. The list is only answered if the request describes the client in X-Mme-Client-Info.

 Requests go only to https URLs of apple.com and its subdomains, whatever the list says.
*/
@interface DAIAppleServices : NSObject
{
    id<DAITransport> _transport;
    NSString *_clientDescription;
    NSString *_userAgent;
    NSDictionary *_addresses;
}

// The client description and the user agent have to be those that belong to the machine identity.
- (id)initWithTransport:(id<DAITransport>)transport
      clientDescription:(NSString *)clientDescription
              userAgent:(NSString *)userAgent;

// The address of a service. Fetches the list when it is needed first.
- (NSURL *)addressOfService:(NSString *)name error:(NSError **)error;

// Sends a request to a service and waits for its reply, whatever the status code is.
- (DAIReply *)replyForMethod:(NSString *)method
                         URL:(NSURL *)url
                 contentType:(NSString *)contentType
                     headers:(NSDictionary *)headers
                        body:(NSData *)body
                       error:(NSError **)error;

// Sends {"Header": header, "Request": request} as a property list and returns the "Response" of the reply. An error that
// the service reports in it becomes an error of the kind DAIErrorService.
- (NSDictionary *)responseForRequest:(NSDictionary *)request
                              header:(NSDictionary *)header
                                 URL:(NSURL *)url
                             headers:(NSDictionary *)headers
                               error:(NSError **)error;

// The error that a reply contains in "Status" or directly ("ec", with a text in "em"), or nil if there is none.
+ (NSError *)errorInResponse:(NSDictionary *)response;

// The error for a status code that means failure.
+ (NSError *)errorForStatusCode:(NSInteger)statusCode;

// The property list in a reply, or nil if there is none or if it is not a dictionary.
+ (NSDictionary *)dictionaryInReply:(DAIReply *)reply;

@end
