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

#import <SecurityInterface/SFCertificateTrustPanel.h>
#import "SFCertificatePanelInternal.h"
#import "SFCertificateViewInternal.h"

@implementation SFCertificateTrustPanel

+ (SFCertificateTrustPanel *)sharedCertificateTrustPanel
{
    static SFCertificateTrustPanel *shared;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        shared = [[SFCertificateTrustPanel alloc] init];
    });
    return shared;
}

- (void)dealloc
{
    [_message release];
    [_informativeText release];
    [_statusText release];
    [super dealloc];
}

- (BOOL)_statusComesFromTrust
{
    return YES;
}

- (NSString *)_standardTitle
{
    return @"Continue";
}

// QUIRK: this panel can always be refused, also when the program gives no title for that. Undocumented; black-box observation on
// macOS 26.7.3 (tier 2). Test: tests/securityinterface_certificate_panels.m
- (NSString *)_alternateTitle
{
    return [super _alternateTitle] ?: @"Cancel";
}

- (void)_showCertificates:(id)sender
{
    _showsCertificates = YES;
    [self performSelector:@selector(_layOut) withObject:nil afterDelay:0 inModes:@[NSRunLoopCommonModes]]; // it replaces the button
}

- (CGFloat)_addContentTo:(NSView *)content y:(CGFloat)y
{
    CGFloat width = [content bounds].size.width - 40;

    if (_showsCertificates) {
        y = [self _addCertificatesTo:content y:y showGroup:YES];
    } else {
        CGFloat right = [content bounds].size.width - 20;
        NSButton *show = [self _addButton:@"Show certificates" action:@selector(_showCertificates:) right:&right to:content];
        [show setFrameOrigin:NSMakePoint(14, y)];
        y = NSMaxY([show frame]) + 8;
    }

    for (NSString *text in @[_informativeText ?: _statusText ?: @"", _message ?: @""]) {
        if ([text length] == 0)
            continue;
        NSFont *font = text == _message ? [NSFont boldSystemFontOfSize:[NSFont systemFontSize]] : [NSFont systemFontOfSize:[NSFont smallSystemFontSize]];
        NSTextField *label = SFMakeLabel(text, font, width);
        [label setFrameOrigin:NSMakePoint(20, y)];
        [content addSubview:label];
        y = NSMaxY([label frame]) + 8;
    }
    return y;
}

- (BOOL)_prepareForTrust:(SecTrustRef)trust message:(NSString *)message
{
    _showsCertificates = NO;
    [_message autorelease];
    _message = [message copy];
    BOOL loaded = [self _loadTrust:trust];
    [_statusText release];
    _statusText = [[[self certificateView] _status] copy];
    return loaded;
}

- (NSInteger)runModalForTrust:(SecTrustRef)trust message:(NSString *)message
{
    return ![self _isInUse:nil] && [self _prepareForTrust:trust message:message] ? [self _runModal] : NSModalResponseCancel;
}

- (void)beginSheetForWindow:(NSWindow *)window modalDelegate:(id)delegate didEndSelector:(SEL)selector contextInfo:(void *)context trust:(SecTrustRef)trust message:(NSString *)message
{
    if (![self _isInUse:window] && [self _prepareForTrust:trust message:message])
        [self _beginSheetForWindow:window modalDelegate:delegate didEndSelector:selector contextInfo:context];
    else
        [self _tellDelegate:delegate didEndSelector:selector returnCode:NSModalResponseCancel contextInfo:context];
}

- (void)setInformativeText:(NSString *)text
{
    [_informativeText autorelease];
    _informativeText = [text copy];
}

- (NSString *)informativeText
{
    return _informativeText;
}

@end
