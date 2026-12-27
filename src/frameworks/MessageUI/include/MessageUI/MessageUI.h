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

#ifndef _MESSAGEUI_H_
#define _MESSAGEUI_H_

#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

FOUNDATION_EXPORT NSErrorDomain const MFMailComposeErrorDomain;

typedef NS_ENUM(NSInteger, MFMailComposeResult) {
	MFMailComposeResultCancelled,
	MFMailComposeResultSaved,
	MFMailComposeResultSent,
	MFMailComposeResultFailed,
};

typedef NS_ERROR_ENUM(MFMailComposeErrorDomain, MFMailComposeErrorCode) {
	MFMailComposeErrorCodeSaveFailed,
	MFMailComposeErrorCodeSendFailed,
};

typedef NS_ENUM(NSInteger, MessageComposeResult) {
	MessageComposeResultCancelled,
	MessageComposeResultSent,
	MessageComposeResultFailed,
};

FOUNDATION_EXPORT NSString * const MFMessageComposeViewControllerAttachmentURL;
FOUNDATION_EXPORT NSString * const MFMessageComposeViewControllerAttachmentAlternateFilename;
FOUNDATION_EXPORT NSString * const MFMessageComposeViewControllerTextMessageAvailabilityDidChangeNotification;
FOUNDATION_EXPORT NSString * const MFMessageComposeViewControllerTextMessageAvailabilityKey;

@class MFMailComposeViewController, MFMessageComposeViewController;

@protocol MFMailComposeViewControllerDelegate <NSObject>
@optional
- (void)mailComposeController:(MFMailComposeViewController *)controller didFinishWithResult:(MFMailComposeResult)result error:(nullable NSError *)error;
@end

@protocol MFMessageComposeViewControllerDelegate <NSObject>
@required
- (void)messageComposeViewController:(MFMessageComposeViewController *)controller didFinishWithResult:(MessageComposeResult)result;
@end

@interface MFMailComposeViewController : UINavigationController
+ (BOOL)canSendMail;
@property (nonatomic, weak, nullable) id<MFMailComposeViewControllerDelegate> mailComposeDelegate;
- (void)setSubject:(NSString *)subject;
- (void)setToRecipients:(nullable NSArray<NSString *> *)toRecipients;
- (void)setCcRecipients:(nullable NSArray<NSString *> *)ccRecipients;
- (void)setBccRecipients:(nullable NSArray<NSString *> *)bccRecipients;
- (void)setMessageBody:(NSString *)body isHTML:(BOOL)isHTML;
- (void)addAttachmentData:(NSData *)attachment mimeType:(NSString *)mimeType fileName:(NSString *)filename;
- (void)setPreferredSendingEmailAddress:(NSString *)emailAddress;
@end

@interface MFMessageComposeViewController : UINavigationController
+ (BOOL)canSendText;
+ (BOOL)canSendSubject;
+ (BOOL)canSendAttachments;
+ (BOOL)isSupportedAttachmentUTI:(NSString *)uti;
@property (nonatomic, weak, nullable) id<MFMessageComposeViewControllerDelegate> messageComposeDelegate;
@property (nonatomic, copy, nullable) NSArray<NSString *> *recipients;
@property (nonatomic, copy, nullable) NSString *body;
@property (nonatomic, copy, nullable) NSString *subject;
@property (nonatomic, copy, readonly, nullable) NSArray<NSDictionary *> *attachments;
- (BOOL)addAttachmentURL:(NSURL *)attachmentURL withAlternateFilename:(nullable NSString *)alternateFilename;
- (BOOL)addAttachmentData:(NSData *)attachmentData typeIdentifier:(NSString *)uti filename:(NSString *)filename;
- (void)disableUserAttachments;
@end

NS_ASSUME_NONNULL_END

#endif
