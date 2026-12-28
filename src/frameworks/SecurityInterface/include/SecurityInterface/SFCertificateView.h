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

// Posted when the user opens or closes one of the two parts of the view.
extern NSString *const SFCertificateViewDisclosureStateDidChange;

// Shows one certificate, with details and trust settings that can be opened.
@interface SFCertificateView : NSVisualEffectView
{
@private
    SecCertificateRef _certificate;
    SecTrustRef _trust;
    NSArray *_chain;
    NSArray *_policies;
    NSScrollView *_scrollView;
    NSString *_status;
    NSInteger _trustChoice;
    BOOL _valid;
    BOOL _trustChoiceChanged;
    BOOL _hidesDetails;
    BOOL _detailsDisclosed;
    BOOL _displaysTrust;
    BOOL _editable;
    BOOL _policiesDisclosed;
}

- (void)setCertificate:(SecCertificateRef)certificate;
- (SecCertificateRef)certificate;

- (void)setPolicies:(id)policies;
- (NSArray *)policies;

- (void)setEditableTrust:(BOOL)editable;
- (BOOL)isEditable;

- (void)setDisplayTrust:(BOOL)display;
- (BOOL)isTrustDisplayed;

- (void)saveTrustSettings;

- (void)setDisplayDetails:(BOOL)display;
- (BOOL)detailsDisplayed;

- (void)setDetailsDisclosed:(BOOL)disclosed;
- (BOOL)detailsDisclosed;

- (void)setPoliciesDisclosed:(BOOL)disclosed;
- (BOOL)policiesDisclosed;

@end
