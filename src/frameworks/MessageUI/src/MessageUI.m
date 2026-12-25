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

#import <MessageUI/MessageUI.h>

// No mail or message account is configured for the system to send through, so canSendMail and canSendText answer NO,
// which the documentation tells apps to check before presenting a composer. The composers still exist (apps
// subclass them) and keep what they are given.

NSErrorDomain const MFMailComposeErrorDomain = @"MFMailComposeErrorDomain";
NSString * const MFMessageComposeViewControllerAttachmentURL = @"MFMessageComposeViewControllerAttachmentURL";
NSString * const MFMessageComposeViewControllerAttachmentAlternateFilename = @"MFMessageComposeViewControllerAttachmentAlternateFilename";
NSString * const MFMessageComposeViewControllerTextMessageAvailabilityDidChangeNotification = @"MFMessageComposeViewControllerTextMessageAvailabilityDidChangeNotification";
NSString * const MFMessageComposeViewControllerTextMessageAvailabilityKey = @"MFMessageComposeViewControllerTextMessageAvailabilityKey";

@implementation MFMailComposeViewController {
	NSString *_subject;
	NSArray<NSString *> *_to, *_cc, *_bcc;
	NSString *_body;
	BOOL _bodyIsHTML;
	NSMutableArray<NSDictionary *> *_attachments;
	NSString *_from;
}

+ (BOOL)canSendMail
{
	return NO;
}

- (void)setSubject:(NSString *)subject { _subject = [subject copy]; }
- (void)setToRecipients:(NSArray<NSString *> *)toRecipients { _to = [toRecipients copy]; }
- (void)setCcRecipients:(NSArray<NSString *> *)ccRecipients { _cc = [ccRecipients copy]; }
- (void)setBccRecipients:(NSArray<NSString *> *)bccRecipients { _bcc = [bccRecipients copy]; }
- (void)setPreferredSendingEmailAddress:(NSString *)emailAddress { _from = [emailAddress copy]; }

- (void)setMessageBody:(NSString *)body isHTML:(BOOL)isHTML
{
	_body = [body copy];
	_bodyIsHTML = isHTML;
}

- (void)addAttachmentData:(NSData *)attachment mimeType:(NSString *)mimeType fileName:(NSString *)filename
{
	if (!_attachments)
		_attachments = [NSMutableArray new];
	[_attachments addObject: @{ @"data": attachment, @"mimeType": mimeType, @"fileName": filename }];
}

@end

// Attachments are refused, as canSendAttachments says.
@implementation MFMessageComposeViewController

+ (BOOL)canSendText { return NO; }
+ (BOOL)canSendSubject { return NO; }
+ (BOOL)canSendAttachments { return NO; }
+ (BOOL)isSupportedAttachmentUTI:(NSString *)uti { return NO; }

- (NSArray<NSDictionary *> *)attachments
{
	return nil;
}

- (BOOL)addAttachmentURL:(NSURL *)attachmentURL withAlternateFilename:(NSString *)alternateFilename
{
	return NO;
}

- (BOOL)addAttachmentData:(NSData *)attachmentData typeIdentifier:(NSString *)uti filename:(NSString *)filename
{
	return NO;
}

- (void)disableUserAttachments
{
}

@end
