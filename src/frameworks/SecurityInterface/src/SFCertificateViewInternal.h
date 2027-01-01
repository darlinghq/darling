/*
 This file is part of Darling.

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

#import <SecurityInterface/SFCertificateView.h>

@interface SFCertificateView (Panel)

// Shows a certificate of a chain. The status comes from the trust when there is one, and is evaluated with the chain otherwise.
- (void)_setCertificate:(SecCertificateRef)certificate chain:(NSArray *)chain trust:(SecTrustRef)trust;
- (OSStatus)_saveTrustSettings;
- (NSString *)_status;
// The choice in the trust menu that is not saved yet, or nil.
- (NSNumber *)_unsavedTrustChoice;
- (void)_setUnsavedTrustChoice:(NSNumber *)choice;
- (CGFloat)_contentHeight;

@end

NSTextField *SFMakeLabel(NSString *text, NSFont *font, CGFloat width);
