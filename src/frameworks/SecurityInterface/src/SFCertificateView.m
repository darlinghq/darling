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

#import "SFCertificateViewInternal.h"
#import "SFCertificateText.h"
#import "SFTrustSettings.h"

NSString *const SFCertificateViewDisclosureStateDidChange = @"SFCertificateViewDisclosureStateDidChange";

static const CGFloat Margin = 12, Indent = 20;

@interface SFCertificateContentView : NSView
@end

@implementation SFCertificateContentView
- (BOOL)isFlipped
{
    return YES;
}
@end

NSTextField *SFMakeLabel(NSString *text, NSFont *font, CGFloat width)
{
    NSTextField *label = [NSTextField wrappingLabelWithString:text ?: @""];
    [label setFont:font];
    [label setSelectable:YES];
    NSSize size = [[label cell] cellSizeForBounds:NSMakeRect(0, 0, width, CGFLOAT_MAX)];
    [label setFrameSize:NSMakeSize(width, ceil(size.height))];
    return label;
}

@implementation SFCertificateView

- (void)_setUp
{
    _scrollView = [[NSScrollView alloc] initWithFrame:[self bounds]];
    [_scrollView setAutoresizingMask:NSViewWidthSizable | NSViewHeightSizable];
    [_scrollView setHasVerticalScroller:YES];
    [_scrollView setAutohidesScrollers:YES];
    [_scrollView setDrawsBackground:NO];
    [_scrollView setDocumentView:[[[SFCertificateContentView alloc] initWithFrame:[self bounds]] autorelease]];
    [self addSubview:_scrollView];
}

- (instancetype)initWithFrame:(NSRect)frame
{
    self = [super initWithFrame:frame];
    if (self)
        [self _setUp];
    return self;
}

// Only the state that a fresh view has too: the certificate is set by the program.
- (instancetype)initWithCoder:(NSCoder *)coder
{
    self = [super initWithCoder:coder];
    if (self) {
        [self setSubviews:@[]];
        [self _setUp];
    }
    return self;
}

- (void)dealloc
{
    if (_certificate)
        CFRelease(_certificate);
    if (_trust)
        CFRelease(_trust);
    [_chain release];
    [_policies release];
    [_scrollView release];
    [_status release];
    [super dealloc];
}

- (void)setFrameSize:(NSSize)size
{
    CGFloat width = [self frame].size.width;
    [super setFrameSize:size];
    if (_scrollView != nil && size.width != width)
        [self _layOutContent];
}

#pragma mark Status

- (void)_evaluate
{
    [_status release];
    _status = nil;
    _valid = NO;
    if (_certificate == NULL)
        return;

    SecTrustRef trust = _trust ? (SecTrustRef)CFRetain(_trust) : NULL;
    if (trust == NULL) {
        NSMutableArray *certificates = [NSMutableArray arrayWithObject:(id)_certificate];
        for (id other in _chain)
            if (!CFEqual(other, _certificate))
                [certificates addObject:other];
        // The policies are about the use of the first certificate of a chain; the others only have to be valid.
        BOOL first = [_chain count] == 0 || CFEqual([_chain objectAtIndex:0], _certificate);
        id basic = [(id)SecPolicyCreateBasicX509() autorelease];
        OSStatus status = SecTrustCreateWithCertificates((CFArrayRef)certificates, first ? (CFArrayRef)[self policies] : (CFArrayRef)@[basic], &trust);
        if (status != errSecSuccess) {
            _status = [[NSString alloc] initWithFormat:@"This certificate cannot be checked (error %d).", (int)status];
            return;
        }
        SecTrustSetNetworkFetchAllowed(trust, false); // the main thread waits for the answer
    }
    CFErrorRef error = NULL;
    _valid = SecTrustEvaluateWithError(trust, &error);
    NSString *reason = [[(NSError *)error autorelease] localizedDescription];
    _status = _valid ? @"This certificate is valid." : [reason length] ? [reason copy] : @"This certificate is not trusted.";
    CFRelease(trust);
}

- (NSString *)_status
{
    return _status;
}

#pragma mark Trust settings

- (void)_readTrustSettings
{
    _trustChoiceChanged = NO;
    _trustChoice = _certificate == NULL ? SFTrustChoiceDefault : SFReadTrustChoice(_certificate, [self policies]);
}

- (OSStatus)_saveTrustSettings
{
    if (!_editable || !_trustChoiceChanged || _certificate == NULL)
        return errSecSuccess;
    OSStatus status = SFSaveTrustChoice(_certificate, [self policies], _trustChoice);
    if (status == errSecSuccess)
        _trustChoiceChanged = NO;
    return status;
}

- (void)saveTrustSettings
{
    OSStatus status = [self _saveTrustSettings];
    if (status != errSecSuccess)
        NSLog(@"SFCertificateView: the trust settings were not saved (%d)", (int)status);
}

- (void)_chooseTrust:(NSPopUpButton *)sender
{
    _trustChoice = [[sender selectedItem] tag];
    _trustChoiceChanged = _trustChoice != SFTrustChoiceMixed;
}

- (NSNumber *)_unsavedTrustChoice
{
    return _trustChoiceChanged ? @(_trustChoice) : nil;
}

- (void)_setUnsavedTrustChoice:(NSNumber *)choice
{
    if (choice == nil)
        return;
    _trustChoice = [choice integerValue];
    _trustChoiceChanged = YES;
    [self _layOutContent];
}

#pragma mark Content

- (void)_discloseTrust:(NSButton *)sender
{
    [self setPoliciesDisclosed:!_policiesDisclosed];
    [[NSNotificationCenter defaultCenter] postNotificationName:SFCertificateViewDisclosureStateDidChange object:self];
}

- (void)_discloseDetails:(NSButton *)sender
{
    [self setDetailsDisclosed:!_detailsDisclosed];
    [[NSNotificationCenter defaultCenter] postNotificationName:SFCertificateViewDisclosureStateDidChange object:self];
}

static void AddBelow(NSView *content, NSView *view, CGFloat x, CGFloat *y)
{
    [view setFrameOrigin:NSMakePoint(x, *y)];
    [content addSubview:view];
    *y = NSMaxY([view frame]) + 4;
}

- (void)_addHeading:(NSString *)title open:(BOOL)open action:(SEL)action to:(NSView *)content y:(CGFloat *)y
{
    NSButton *triangle = [[[NSButton alloc] initWithFrame:NSMakeRect(Margin, *y + 6, 13, 13)] autorelease];
    [triangle setBezelStyle:NSBezelStyleDisclosure];
    [triangle setButtonType:NSButtonTypePushOnPushOff];
    [triangle setTitle:@""];
    [triangle setState:open ? NSControlStateValueOn : NSControlStateValueOff];
    [triangle setTarget:self];
    [triangle setAction:action];
    [triangle setAccessibilityLabel:title];
    [content addSubview:triangle];
    *y += 4;
    AddBelow(content, SFMakeLabel(title, [NSFont boldSystemFontOfSize:[NSFont smallSystemFontSize]], [content bounds].size.width - 2 * Margin - Indent), Margin + Indent, y);
}

- (NSPopUpButton *)_trustPopUp
{
    NSPopUpButton *popUp = [[[NSPopUpButton alloc] initWithFrame:NSMakeRect(0, 0, 220, 26) pullsDown:NO] autorelease];
    NSArray *titles = @[@"Decide automatically", @"Always trust", @"Never trust", @"Several settings"];
    for (NSInteger choice = SFTrustChoiceDefault; choice <= (_trustChoice == SFTrustChoiceMixed ? SFTrustChoiceMixed : SFTrustChoiceNever); choice++) {
        [popUp addItemWithTitle:[titles objectAtIndex:choice]];
        [[popUp lastItem] setTag:choice];
    }
    [popUp selectItemWithTag:_trustChoice];
    [popUp setEnabled:_editable];
    [popUp setTarget:self];
    [popUp setAction:@selector(_chooseTrust:)];
    return popUp;
}

- (void)_layOutContent
{
    NSView *content = [_scrollView documentView];
    [content setSubviews:@[]];
    CGFloat width = [_scrollView contentSize].width, y = Margin;
    [content setFrameSize:NSMakeSize(width, 0)];

    if (_certificate != NULL && width > 2 * Margin + Indent) {
        CGFloat textWidth = width - 2 * Margin;
        NSFont *small = [NSFont systemFontOfSize:[NSFont smallSystemFontSize]];
        NSString *name = [(NSString *)SecCertificateCopySubjectSummary(_certificate) autorelease];
        AddBelow(content, SFMakeLabel([name length] ? name : @"Unnamed certificate", [NSFont boldSystemFontOfSize:[NSFont systemFontSize]], textWidth), Margin, &y);

        NSDictionary *values = [(NSDictionary *)SecCertificateCopyValues(_certificate, (CFArrayRef)@[(id)kSecOIDX509V1ValidityNotAfter], NULL) autorelease];
        NSDate *after = SFDateInValues(values, kSecOIDX509V1ValidityNotAfter);
        if (after != nil) {
            NSString *text = [NSString stringWithFormat:[after timeIntervalSinceNow] < 0 ? @"Expired on %@" : @"Valid until %@", SFFormattedDate(after)];
            AddBelow(content, SFMakeLabel(text, small, textWidth), Margin, &y);
        }
        NSTextField *status = SFMakeLabel(_status, small, textWidth);
        [status setTextColor:_valid ? [NSColor systemGreenColor] : [NSColor systemRedColor]];
        AddBelow(content, status, Margin, &y);

        if (_displaysTrust) {
            [self _addHeading:@"Trust" open:_policiesDisclosed action:@selector(_discloseTrust:) to:content y:&y];
            if (_policiesDisclosed)
                AddBelow(content, [self _trustPopUp], Margin + Indent, &y);
        }
        if (!_hidesDetails) {
            [self _addHeading:@"Details" open:_detailsDisclosed action:@selector(_discloseDetails:) to:content y:&y];
            if (_detailsDisclosed)
                AddBelow(content, SFMakeLabel(SFDetailsOfCertificate(_certificate), small, textWidth - Indent), Margin + Indent, &y);
        }
    }
    [content setFrameSize:NSMakeSize(width, MAX(y + Margin, [_scrollView contentSize].height))];
    [content setNeedsDisplay:YES];
}

- (CGFloat)_contentHeight
{
    CGFloat height = 0;
    for (NSView *view in [[_scrollView documentView] subviews])
        height = MAX(height, NSMaxY([view frame]));
    return height + Margin;
}

#pragma mark Properties

- (void)_setCertificate:(SecCertificateRef)certificate chain:(NSArray *)chain trust:(SecTrustRef)trust
{
    if (certificate)
        CFRetain(certificate);
    if (_certificate)
        CFRelease(_certificate);
    _certificate = certificate;
    if (trust)
        CFRetain(trust);
    if (_trust)
        CFRelease(_trust);
    _trust = trust;
    [chain retain];
    [_chain release];
    _chain = chain;
    [self _evaluate];
    [self _readTrustSettings];
    [self _layOutContent];
}

- (void)setCertificate:(SecCertificateRef)certificate
{
    [self _setCertificate:certificate chain:nil trust:NULL];
}

- (SecCertificateRef)certificate
{
    return _certificate;
}

- (void)setPolicies:(id)policies
{
    if ([policies isKindOfClass:[NSArray class]] && [policies count] == 0)
        policies = nil;
    NSArray *list = policies == nil || [policies isKindOfClass:[NSArray class]] ? [policies copy] : [[NSArray alloc] initWithObjects:policies, nil];
    [_policies release];
    _policies = list;
    [self _evaluate];
    [self _readTrustSettings];
    [self _layOutContent];
}

- (NSArray *)policies
{
    if (_policies != nil)
        return [[_policies retain] autorelease];
    return @[[(id)SecPolicyCreateBasicX509() autorelease]];
}

- (void)setEditableTrust:(BOOL)editable
{
    _editable = editable;
    if (editable)
        _displaysTrust = YES;
    [self _layOutContent];
}

- (BOOL)isEditable
{
    return _editable;
}

// Hidden settings stay editable (black-box observation on macOS 26.7.3).
- (void)setDisplayTrust:(BOOL)display
{
    _displaysTrust = display;
    [self _layOutContent];
}

- (BOOL)isTrustDisplayed
{
    return _displaysTrust;
}

- (void)setDisplayDetails:(BOOL)display
{
    _hidesDetails = !display;
    [self _layOutContent];
}

- (BOOL)detailsDisplayed
{
    return !_hidesDetails;
}

- (void)setDetailsDisclosed:(BOOL)disclosed
{
    _detailsDisclosed = disclosed;
    [self _layOutContent];
}

- (BOOL)detailsDisclosed
{
    return _detailsDisclosed;
}

- (void)setPoliciesDisclosed:(BOOL)disclosed
{
    _policiesDisclosed = disclosed;
    [self _layOutContent];
}

- (BOOL)policiesDisclosed
{
    return _policiesDisclosed;
}

@end
