/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel
 Copyright (C) 2026 Darling Team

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

#import <AppKit/AppKit.h>
#import <Security/Security.h>
#import <SecurityInterface/SFCertificateView.h>

// Shows one or more certificates in a panel or sheet.
@interface SFCertificatePanel : NSPanel
{
@private
    SFCertificateView *_certificateView;
    NSArray *_chain;
    SecTrustRef _trust;
    NSArray *_policies;
    NSString *_defaultButtonTitle;
    NSString *_alternateButtonTitle;
    NSString *_helpAnchor;
    NSTableView *_chainTable;
    BOOL _hidesHelp;
    BOOL _showsGroup;
    NSUInteger _shownIndex;
    NSMutableDictionary *_trustChoices;
}

+ (SFCertificatePanel *)sharedCertificatePanel;

- (NSInteger)runModalForTrust:(SecTrustRef)trust showGroup:(BOOL)showGroup;
- (NSInteger)runModalForCertificates:(NSArray *)certificates showGroup:(BOOL)showGroup;

// The selector has the form -createPanelDidEnd:(NSWindow *)sheet returnCode:(NSInteger)returnCode contextInfo:(void *)contextInfo.
- (void)beginSheetForWindow:(NSWindow *)docWindow
              modalDelegate:(id)delegate
             didEndSelector:(SEL)didEndSelector
                contextInfo:(void *)contextInfo
               certificates:(NSArray *)certificates
                  showGroup:(BOOL)showGroup;
- (void)beginSheetForWindow:(NSWindow *)docWindow
              modalDelegate:(id)delegate
             didEndSelector:(SEL)didEndSelector
                contextInfo:(void *)contextInfo
                      trust:(SecTrustRef)trust
                  showGroup:(BOOL)showGroup;

- (void)setPolicies:(id)policies;
- (NSArray *)policies;

- (void)setDefaultButtonTitle:(NSString *)title;
- (void)setAlternateButtonTitle:(NSString *)title;

- (void)setShowsHelp:(BOOL)showsHelp;
- (BOOL)showsHelp;

- (void)setHelpAnchor:(NSString *)anchor;
- (NSString *)helpAnchor;

- (SFCertificateView *)certificateView;

@end

@interface NSObject (SFCertificatePanelDelegate)
- (BOOL)certificatePanelShowHelp:(SFCertificatePanel *)sender;
@end
