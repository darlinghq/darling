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

#import <SecurityInterface/SFCertificatePanel.h>

// Shows the result of a trust evaluation, and lets the user go on or not and change the trust settings of the certificates.
@interface SFCertificateTrustPanel : SFCertificatePanel
{
@private
    NSString *_message;
    NSString *_informativeText;
    NSString *_statusText;
    BOOL _showsCertificates;
}

+ (SFCertificateTrustPanel *)sharedCertificateTrustPanel;

- (NSInteger)runModalForTrust:(SecTrustRef)trust message:(NSString *)message;

// The selector has the form -createPanelDidEnd:(NSWindow *)sheet returnCode:(NSInteger)returnCode contextInfo:(void *)contextInfo.
- (void)beginSheetForWindow:(NSWindow *)docWindow
              modalDelegate:(id)delegate
             didEndSelector:(SEL)didEndSelector
                contextInfo:(void *)contextInfo
                      trust:(SecTrustRef)trust
                    message:(NSString *)message;

- (void)setInformativeText:(NSString *)informativeText;
- (NSString *)informativeText;

@end
