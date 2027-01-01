/*
 This file is part of Darling.

 Copyright (C) 2022 Darling Team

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

#include <Foundation/Foundation.h>
#include <TargetConditionals.h>

#ifndef _AS_PRESENTATION_ANCHOR_DEFINED
#define _AS_PRESENTATION_ANCHOR_DEFINED
#if TARGET_OS_IPHONE
@class UIWindow;
typedef UIWindow *ASPresentationAnchor;
#else
@class NSWindow;
typedef NSWindow *ASPresentationAnchor;
#endif
#endif

@class ASWebAuthenticationSession;

typedef void (^ASWebAuthenticationSessionCompletionHandler)(NSURL * _Nullable callbackURL, NSError * _Nullable error) NS_SWIFT_NAME(ASWebAuthenticationSession.CompletionHandler);

@protocol ASWebAuthenticationPresentationContextProviding <NSObject>
- (ASPresentationAnchor _Nonnull)presentationAnchorForWebAuthenticationSession:(ASWebAuthenticationSession * _Nonnull)session;
@end

extern NSErrorDomain const ASWebAuthenticationSessionErrorDomain;

typedef NS_ERROR_ENUM(ASWebAuthenticationSessionErrorDomain, ASWebAuthenticationSessionErrorCode) {
    ASWebAuthenticationSessionErrorCodeCanceledLogin = 1,
    ASWebAuthenticationSessionErrorCodePresentationContextNotProvided = 2,
    ASWebAuthenticationSessionErrorCodePresentationContextInvalid = 3,
};

@interface ASWebAuthenticationSession : NSObject
- (instancetype _Nonnull)initWithURL:(NSURL * _Nonnull)URL callbackURLScheme:(NSString * _Nullable)callbackURLScheme completionHandler:(ASWebAuthenticationSessionCompletionHandler _Nonnull)completionHandler;
@property (nonatomic, weak, nullable) id<ASWebAuthenticationPresentationContextProviding> presentationContextProvider;
@property (nonatomic) BOOL prefersEphemeralWebBrowserSession;
@property (nonatomic, readonly) BOOL canStart;
- (BOOL)start;
- (void)cancel;
@end
