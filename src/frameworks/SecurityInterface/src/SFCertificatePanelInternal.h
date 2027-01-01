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

#import <SecurityInterface/SFCertificatePanel.h>

@interface SFCertificatePanel (Subclass)

// Whether the panel is on screen already, or the window has another sheet. Then a new one is refused.
- (BOOL)_isInUse:(NSWindow *)window;
- (BOOL)_loadTrust:(SecTrustRef)trust;
- (NSInteger)_runModal;
- (void)_beginSheetForWindow:(NSWindow *)window modalDelegate:(id)delegate didEndSelector:(SEL)selector contextInfo:(void *)context;

// Builds the content for the current certificates from the bottom up. y is the first free place above the buttons.
- (void)_layOut;
- (CGFloat)_addCertificatesTo:(NSView *)content y:(CGFloat)y showGroup:(BOOL)showGroup;
- (CGFloat)_addContentTo:(NSView *)content y:(CGFloat)y;
- (NSButton *)_addButton:(NSString *)title action:(SEL)action right:(CGFloat *)right to:(NSView *)content;
- (BOOL)_statusComesFromTrust; // the trust of the program, not an evaluation with the policies of the panel
- (NSString *)_standardTitle; // of the default button
- (void)_tellDelegate:(id)delegate didEndSelector:(SEL)selector returnCode:(NSInteger)code contextInfo:(void *)context;
- (NSString *)_alternateTitle;

@end
