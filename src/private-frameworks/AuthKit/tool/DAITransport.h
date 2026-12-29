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

#import <Foundation/Foundation.h>

@interface DAIReply : NSObject
{
    NSInteger _statusCode;
    NSData *_body;
}
- (id)initWithStatusCode:(NSInteger)statusCode body:(NSData *)body;
- (NSInteger)statusCode;
- (NSData *)body;
@end

// How requests reach Apple's services. Tests provide another implementation, which asks a server of their own.
@protocol DAITransport <NSObject>

// Sends the request and waits for the reply, whatever its status code is. Redirects are not followed. The URL, the method,
// the header fields and the body of the request are used. Returns nil and an error if there is no reply.
- (DAIReply *)replyForRequest:(NSURLRequest *)request error:(NSError **)error;

@end

/*
 HTTPS with libcurl.

 gsa.apple.com has a certificate that is issued below Apple's own root certificate, which is not one of the generally
 trusted ones. It has to be trusted in addition to them, for these connections only. NSURLSession has no way to do that in
 Darling: a session trusts the certificates in /etc/ssl/cert.pem, and does not offer its delegate the server's certificate.
*/
@interface DAICurlTransport : NSObject <DAITransport>
{
    NSData *_certificates;
}

// The generally trusted certificates (libcurl's own file) together with Apple's root certificate.
- (id)init;

// Certificates in PEM format to trust in addition to the generally trusted ones. Returns nil if those cannot be read.
- (id)initWithAdditionalCertificates:(NSData *)certificates;

@end
