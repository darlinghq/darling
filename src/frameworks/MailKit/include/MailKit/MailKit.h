/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef MAILKIT_H
#define MAILKIT_H

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>

#ifndef MAILKIT_EXPORT
#define MAILKIT_EXPORT __attribute__((visibility("default")))
#endif

MAILKIT_EXPORT extern NSString * const MEComposeSessionErrorDomain;
MAILKIT_EXPORT extern NSString * const MEContentBlockerMangerReload;
MAILKIT_EXPORT extern NSString * const MEMailAppExtensionsEnabledStateChanged;
MAILKIT_EXPORT extern NSString * const MEMailExtensionCapabilitiesKey;
MAILKIT_EXPORT extern NSString * const MEMailExtensionCapabilityComposeSession;
MAILKIT_EXPORT extern NSString * const MEMailExtensionCapabilityContentBlocking;
MAILKIT_EXPORT extern NSString * const MEMailExtensionCapabilityMessageActions;
MAILKIT_EXPORT extern NSString * const MEMailExtensionCapabilityMessageSecurity;
MAILKIT_EXPORT extern NSString * const MEMailExtensionErrorDomain;
MAILKIT_EXPORT extern NSString * const MEMailExtensionErrorExtensionIdentifierKey;
MAILKIT_EXPORT extern NSString * const MEMailExtensionIsErrorHandlerKey;
MAILKIT_EXPORT extern NSString * const MEMessageSecurityErrorDomain;
MAILKIT_EXPORT extern NSString * const MEVisibleMessagesReload;

/* GUESS: signatures unknown. */
MAILKIT_EXPORT void *MEMailExtensionsLog(void);

@class MEAppExtensionsController;
@class MEComposeContext;
@class MEComposeSession;
@class MEEmailAddress;
@class MEMessage;
@class MEMessageRecipients;
@class MEMessageSenderMetadata;

MAILKIT_EXPORT @interface MEAddressAnnotation : NSObject @end
MAILKIT_EXPORT @interface MEAppExtensionsController : NSObject
+ (instancetype)sharedInstance;
// GUESS: the types (see PROVENANCE.md).
- (id)registerMailAppExtensionsObserver:(id)observer capabilities:(NSUInteger)capabilities includeDisabled:(BOOL)includeDisabled completion:(id)completion;
- (BOOL)hasSecurityExtensionsEnabled;
@end
MAILKIT_EXPORT @interface MEComposeContext : NSObject
- (instancetype)initWithAction:(NSInteger)action
               originalMessage:(MEMessage *)originalMessage
                    shouldSign:(BOOL)shouldSign
                      isSigned:(BOOL)isSigned
                 shouldEncrypt:(BOOL)shouldEncrypt
                   isEncrypted:(BOOL)isEncrypted;
- (NSUUID *)contextID;
- (NSInteger)action;
- (MEMessage *)originalMessage;
- (BOOL)shouldSign;
- (BOOL)isSigned;
- (BOOL)shouldEncrypt;
- (BOOL)isEncrypted;
@end
MAILKIT_EXPORT @interface MEComposeExtensionValidationError : NSObject @end
MAILKIT_EXPORT @interface MEComposeExtensionsHelper : NSObject
- (instancetype)initWithComposeSession:(MEComposeSession *)composeSession
                  extensionsController:(MEAppExtensionsController *)extensionsController
                          iconReloader:(id)iconReloader;
- (MEComposeSession *)composeSession;
- (MEAppExtensionsController *)extensionsController;
@end
MAILKIT_EXPORT @interface MEComposeSession : NSObject
- (instancetype)initWithSessionID:(NSUUID *)sessionID
                   composeContext:(MEComposeContext *)composeContext
                      mailMessage:(MEMessage *)mailMessage;
- (NSUUID *)sessionID;
- (MEComposeContext *)composeContext;
- (MEMessage *)mailMessage;
@end
MAILKIT_EXPORT @interface MEContentRuleListManager : NSObject @end
MAILKIT_EXPORT @interface MEDecodeContext : NSObject @end
MAILKIT_EXPORT @interface MEDecodedMessage : NSObject @end
MAILKIT_EXPORT @interface MEDecodedMessageBanner : NSObject @end
MAILKIT_EXPORT @interface MEEmailAddress : NSObject <NSCopying>
- (instancetype)initWithRawString:(NSString *)rawString;
- (NSString *)rawString;
- (NSString *)addressString; // nil unless the raw string is one address
@end
MAILKIT_EXPORT @interface MEEncodedOutgoingMessage : NSObject @end
MAILKIT_EXPORT @interface MEExtensionManager : NSObject
+ (void)reloadContentBlockerWithIdentifier:(NSString *)identifier completionHandler:(void (^)(NSError *error))completionHandler;
+ (void)reloadVisibleMessagesWithCompletionHandler:(void (^)(NSError *error))completionHandler;
@end
MAILKIT_EXPORT @interface MEMailComposeToolbarItemInfo : NSObject @end
MAILKIT_EXPORT @interface MEMessage : NSObject
- (instancetype)initWithState:(NSInteger)state
              encryptionState:(NSInteger)encryptionState
               signatureState:(NSInteger)signatureState
                      subject:(NSString *)subject
                   recipients:(MEMessageRecipients *)recipients
                         from:(id)from
                     dataSent:(NSDate *)dateSent
                 dateReceived:(NSDate *)dateReceived
                      headers:(NSDictionary<NSString *, NSArray<NSString *> *> *)headers
                      rawData:(NSData *)rawData
               senderMetadata:(MEMessageSenderMetadata *)senderMetadata;
- (NSInteger)state;
- (NSInteger)encryptionState;
- (NSInteger)signatureState;
- (NSString *)subject;
- (MEMessageRecipients *)recipients;
- (MEEmailAddress *)fromAddress;
- (NSArray<MEEmailAddress *> *)toAddresses;
- (NSArray<MEEmailAddress *> *)ccAddresses;
- (NSArray<MEEmailAddress *> *)bccAddresses;
- (NSArray<MEEmailAddress *> *)replyToAddresses;
- (NSArray<MEEmailAddress *> *)allRecipientAddresses;
- (NSDate *)dateSent;
- (NSDate *)dateReceived;
- (NSDictionary<NSString *, NSArray<NSString *> *> *)headers;
- (NSData *)rawData;
- (MEMessageSenderMetadata *)senderMetadata;
@end
MAILKIT_EXPORT @interface MEMessageAction : NSObject @end
MAILKIT_EXPORT @interface MEMessageActionDecision : NSObject @end
MAILKIT_EXPORT @interface MEMessageActionDestination : NSObject @end
MAILKIT_EXPORT @interface MEMessageActionFlagChange : NSObject @end
MAILKIT_EXPORT @interface MEMessageEncodingResult : NSObject @end
MAILKIT_EXPORT @interface MEMessageRecipients : NSObject
- (instancetype)initWithStringsTo:(NSArray<NSString *> *)to
                               cc:(NSArray<NSString *> *)cc
                              bcc:(NSArray<NSString *> *)bcc
                          replyTo:(NSArray<NSString *> *)replyTo;
- (NSArray<MEEmailAddress *> *)to;
- (NSArray<MEEmailAddress *> *)cc;
- (NSArray<MEEmailAddress *> *)bcc;
- (NSArray<MEEmailAddress *> *)replyTo;
- (NSArray<MEEmailAddress *> *)allRecipients;
@end
MAILKIT_EXPORT @interface MEMessageSecurityInformation : NSObject @end
MAILKIT_EXPORT @interface MEMessageSenderMetadata : NSObject @end
MAILKIT_EXPORT @interface MEMessageSigner : NSObject @end
MAILKIT_EXPORT @interface MEOutgoingMessageEncodingStatus : NSObject @end
MAILKIT_EXPORT @interface MERemoteExtension : NSObject @end
MAILKIT_EXPORT @interface MESecureMessageCompositionHandler : NSObject
- (instancetype)initWithSMIMEImplementation:(id)smimeImplementation
                       extensionsController:(MEAppExtensionsController *)extensionsController;
- (MEAppExtensionsController *)extensionsController;
@end
MAILKIT_EXPORT @interface MEExtensionHostContext : NSExtensionContext @end
MAILKIT_EXPORT @interface MEExtensionViewController : NSViewController @end
MAILKIT_EXPORT @interface MERemoteExtensionContext : NSExtensionContext @end

#endif
