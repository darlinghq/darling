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

#import "SFCertificatePanelInternal.h"
#import "SFCertificateText.h"
#import "SFCertificateViewInternal.h"
#import <objc/message.h>

static const CGFloat Width = 484, Margin = 20, ButtonHeight = 32, RowHeight = 18;

@interface SFCertificatePanel () <NSTableViewDataSource, NSTableViewDelegate>
@end

@implementation SFCertificatePanel

+ (SFCertificatePanel *)sharedCertificatePanel
{
    static SFCertificatePanel *shared;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        shared = [[SFCertificatePanel alloc] init];
    });
    return shared;
}

- (instancetype)init
{
    return [self initWithContentRect:NSMakeRect(0, 0, Width, 200) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:YES];
}

- (instancetype)initWithContentRect:(NSRect)rect styleMask:(NSWindowStyleMask)mask backing:(NSBackingStoreType)backing defer:(BOOL)defer
{
    self = [super initWithContentRect:rect styleMask:mask backing:backing defer:defer];
    if (self) {
        [self setReleasedWhenClosed:NO];
        _certificateView = [[SFCertificateView alloc] initWithFrame:NSMakeRect(0, 0, Width - 2 * Margin, 120)];
        [_certificateView setEditableTrust:YES];
        [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(_disclosureChanged:) name:SFCertificateViewDisclosureStateDidChange object:_certificateView];
    }
    return self;
}

- (void)dealloc
{
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    [_chainTable setDataSource:nil];
    [_chainTable setDelegate:nil];
    [_chainTable release];
    [_certificateView release];
    [_chain release];
    if (_trust)
        CFRelease(_trust);
    [_policies release];
    [_defaultButtonTitle release];
    [_alternateButtonTitle release];
    [_helpAnchor release];
    [_trustChoices release];
    [super dealloc];
}

#pragma mark Certificates

// Takes the chain from the trust. Returns NO when there is no certificate to show.
- (BOOL)_loadTrust:(SecTrustRef)trust
{
    if (trust)
        CFRetain(trust);
    if (_trust)
        CFRelease(_trust);
    _trust = trust;
    [_chain release];
    _chain = nil;
    [_trustChoices release];
    _trustChoices = [[NSMutableDictionary alloc] init];
    if (trust == NULL)
        return NO;

    (void)SecTrustEvaluateWithError(trust, NULL); // finds the other certificates of the chain
    NSMutableArray *chain = [NSMutableArray array];
    for (CFIndex i = 0; i < SecTrustGetCertificateCount(trust); i++) {
        SecCertificateRef certificate = SecTrustGetCertificateAtIndex(trust, i);
        if (certificate != NULL)
            [chain addObject:(id)certificate];
    }
    _chain = [chain copy];
    if ([chain count] == 0)
        return NO;
    [self _showCertificateAtIndex:0];
    return YES;
}

- (BOOL)_loadCertificates:(NSArray *)certificates
{
    SecTrustRef trust = NULL;
    if ([certificates count] > 0) {
        OSStatus status = SecTrustCreateWithCertificates((CFArrayRef)certificates, (CFArrayRef)[self policies], &trust);
        if (status != errSecSuccess)
            NSLog(@"SFCertificatePanel: the certificates cannot be shown (%d)", (int)status);
        else
            SecTrustSetNetworkFetchAllowed(trust, false); // the main thread waits for the evaluation
    }
    BOOL loaded = [self _loadTrust:trust];
    if (trust)
        CFRelease(trust);
    return loaded;
}

- (BOOL)_statusComesFromTrust
{
    return _policies == nil;
}

// Trust settings of every certificate are for the use that the panel is about.
- (void)_showCertificateAtIndex:(NSUInteger)index
{
    NSArray *policies = _policies;
    CFArrayRef own = NULL;
    if (policies == nil && SecTrustCopyPolicies(_trust, &own) == errSecSuccess)
        policies = [(NSArray *)own autorelease];
    _shownIndex = index;
    [_certificateView setCertificate:NULL];
    [_certificateView setPolicies:policies];
    [_certificateView _setCertificate:(SecCertificateRef)[_chain objectAtIndex:index] chain:_chain trust:index == 0 && [self _statusComesFromTrust] ? _trust : NULL];
    [_certificateView _setUnsavedTrustChoice:[_trustChoices objectForKey:@(index)]];
}

- (void)_keepTrustChoice
{
    NSNumber *choice = [_certificateView _unsavedTrustChoice];
    if (choice != nil)
        [_trustChoices setObject:choice forKey:@(_shownIndex)];
}

// The table starts with the root certificate.
- (NSInteger)numberOfRowsInTableView:(NSTableView *)table
{
    return [_chain count];
}

- (id)tableView:(NSTableView *)table objectValueForTableColumn:(NSTableColumn *)column row:(NSInteger)row
{
    NSString *name = [(NSString *)SecCertificateCopySubjectSummary((SecCertificateRef)[_chain objectAtIndex:[_chain count] - 1 - row]) autorelease];
    return [SFIndentation(row) stringByAppendingString:[name length] ? name : @"Unnamed certificate"];
}

- (void)tableViewSelectionDidChange:(NSNotification *)note
{
    NSInteger row = [_chainTable selectedRow];
    if (row >= 0 && row < (NSInteger)[_chain count]) {
        [self _keepTrustChoice];
        [self _showCertificateAtIndex:[_chain count] - 1 - row];
        [self performSelector:@selector(_layOut) withObject:nil afterDelay:0 inModes:@[NSRunLoopCommonModes]]; // it replaces the table
    }
}

#pragma mark Content

- (NSString *)_standardTitle
{
    return @"OK";
}

- (NSString *)_alternateTitle
{
    return _alternateButtonTitle;
}

- (NSButton *)_addButton:(NSString *)title action:(SEL)action right:(CGFloat *)right to:(NSView *)content
{
    NSButton *button = [NSButton buttonWithTitle:title target:self action:action];
    [button sizeToFit];
    CGFloat width = MAX(80, [button frame].size.width);
    [button setFrame:NSMakeRect(*right - width, Margin - 6, width, ButtonHeight)];
    [content addSubview:button];
    *right -= width + 4;
    return button;
}

- (CGFloat)_addCertificatesTo:(NSView *)content y:(CGFloat)y showGroup:(BOOL)showGroup
{
    CGFloat width = [content bounds].size.width - 2 * Margin;
    BOOL open = [_certificateView detailsDisclosed] || ([_certificateView policiesDisclosed] && [_certificateView isTrustDisplayed]);
    [_certificateView setFrame:NSMakeRect(Margin, y, width, 100)];
    [_certificateView setFrameSize:NSMakeSize(width, MIN([_certificateView _contentHeight], open ? 320 : 180))];
    [content addSubview:_certificateView];
    y = NSMaxY([_certificateView frame]) + 8;
    if (!showGroup)
        return y;

    NSScrollView *scroll = [[[NSScrollView alloc] initWithFrame:NSMakeRect(Margin, y, width, MIN(MAX([_chain count], 2), 5) * (RowHeight + 2) + 4)] autorelease];
    [scroll setHasVerticalScroller:YES];
    [scroll setAutohidesScrollers:YES];
    [scroll setBorderType:NSBezelBorder];
    NSTableView *table = [[NSTableView alloc] initWithFrame:[[scroll contentView] bounds]];
    NSTableColumn *column = [[[NSTableColumn alloc] initWithIdentifier:@"name"] autorelease];
    [column setWidth:width - 24];
    [column setEditable:NO];
    [table addTableColumn:column];
    [table setHeaderView:nil];
    [table setRowHeight:RowHeight];
    [table setAllowsEmptySelection:NO];
    [table setDataSource:self];
    [table reloadData];
    [table selectRowIndexes:[NSIndexSet indexSetWithIndex:[_chain count] - 1 - _shownIndex] byExtendingSelection:NO];
    [table setDelegate:self];
    [scroll setDocumentView:table];
    _chainTable = table;
    [content addSubview:scroll];
    return NSMaxY([scroll frame]) + 8;
}

- (CGFloat)_addContentTo:(NSView *)content y:(CGFloat)y
{
    return [self _addCertificatesTo:content y:y showGroup:_showsGroup];
}

- (void)_layOut
{
    NSView *content = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, Width, 200)] autorelease];
    [_chainTable setDataSource:nil];
    [_chainTable setDelegate:nil];
    [_chainTable release];
    _chainTable = nil;

    // QUIRK: the Return key does not answer a certificate panel, and a panel without an alternate button has no answer for Escape.
    // Undocumented; black-box observation on macOS 26.7.3 (tier 2). Test: tests/securityinterface_certificate_panels.m
    CGFloat right = Width - Margin + 6;
    [self _addButton:_defaultButtonTitle ?: [self _standardTitle] action:@selector(_accept:) right:&right to:content];
    NSString *alternate = [self _alternateTitle];
    if (alternate != nil)
        [[self _addButton:alternate action:@selector(_refuse:) right:&right to:content] setKeyEquivalent:@"\e"];
    if ([self showsHelp]) {
        NSButton *help = [[[NSButton alloc] initWithFrame:NSMakeRect(Margin, Margin - 3, 25, 25)] autorelease];
        [help setBezelStyle:NSBezelStyleHelpButton];
        [help setTitle:@""];
        [help setTarget:self];
        [help setAction:@selector(_help:)];
        [content addSubview:help];
    }

    CGFloat height = [self _addContentTo:content y:Margin + ButtonHeight + 8] + Margin - 8;
    NSRect frame = [self frame], new = [self frameRectForContentRect:NSMakeRect(0, 0, Width, height)];
    new.origin = NSMakePoint(NSMinX(frame), NSMaxY(frame) - new.size.height); // the top stays in place
    [content setFrameSize:NSMakeSize(Width, height)];
    [self setContentView:content];
    [self setFrame:new display:[self isVisible]];
}

- (void)_disclosureChanged:(NSNotification *)note
{
    // The view that sent this is inside the content that gets replaced.
    [self performSelector:@selector(_layOut) withObject:nil afterDelay:0 inModes:@[NSRunLoopCommonModes]];
}

#pragma mark Answers

- (void)_endWithCode:(NSInteger)code
{
    NSWindow *parent = [self sheetParent];
    if (parent != nil)
        [parent endSheet:self returnCode:code];
    else
        [NSApp stopModalWithCode:code];
}

// Returns NO, and tells the user, when the settings could not be saved.
- (BOOL)_saveTrustSettings
{
    [self _keepTrustChoice];
    NSUInteger shown = _shownIndex, saved = 0;
    OSStatus status = errSecSuccess;
    for (NSNumber *index in [_trustChoices allKeys]) {
        [self _showCertificateAtIndex:[index unsignedIntegerValue]];
        status = [_certificateView _saveTrustSettings];
        if (status != errSecSuccess)
            break;
        [_trustChoices removeObjectForKey:index];
        saved++;
    }
    if (status == errSecSuccess) {
        if (_shownIndex != shown)
            [self _showCertificateAtIndex:shown];
        return YES;
    }
    [self _layOut];
    if (saved > 0 || (status != errSecUserCanceled && status != errAuthorizationCanceled)) {
        NSString *reason = [(NSString *)SecCopyErrorMessageString(status, NULL) autorelease];
        NSAlert *alert = [[[NSAlert alloc] init] autorelease];
        [alert setMessageText:saved > 0 ? @"Only some of the trust settings were saved." : @"The trust settings could not be saved."];
        [alert setInformativeText:reason ?: [NSString stringWithFormat:@"Error %d", (int)status]];
        [alert runModal];
    }
    return NO;
}

- (void)_accept:(id)sender
{
    if ([self _saveTrustSettings])
        [self _endWithCode:NSModalResponseOK];
}

- (void)_refuse:(id)sender
{
    [self _endWithCode:NSModalResponseCancel];
}

- (void)cancelOperation:(id)sender
{
    if ([self _alternateTitle] != nil)
        [self _refuse:sender];
}

- (void)_help:(id)sender
{
    id delegate = [self delegate];
    if ([delegate respondsToSelector:@selector(certificatePanelShowHelp:)] && [delegate certificatePanelShowHelp:self])
        return;
    if (_helpAnchor != nil)
        [[NSHelpManager sharedHelpManager] openHelpAnchor:_helpAnchor inBook:nil];
    else
        NSBeep(); // the page that macOS has for this is not part of Darling
}

#pragma mark Showing the panel

- (BOOL)_isInUse:(NSWindow *)window
{
    BOOL inUse = [self isVisible] || [window attachedSheet] != nil;
    if (inUse)
        NSLog(@"SFCertificatePanel: a panel is shown already");
    return inUse;
}

- (NSInteger)_runModal
{
    [self _layOut];
    [self center];
    NSInteger code = [NSApp runModalForWindow:self];
    [self orderOut:nil];
    return code;
}

- (void)_tellDelegate:(id)delegate didEndSelector:(SEL)selector returnCode:(NSInteger)code contextInfo:(void *)context
{
    if (delegate != nil && selector != NULL)
        ((void (*)(id, SEL, NSWindow *, NSInteger, void *))objc_msgSend)(delegate, selector, self, code, context);
}

- (void)_beginSheetForWindow:(NSWindow *)window modalDelegate:(id)delegate didEndSelector:(SEL)selector contextInfo:(void *)context
{
    [self _layOut];
    [window beginSheet:self completionHandler:^(NSInteger code) {
        [self orderOut:nil];
        [self _tellDelegate:delegate didEndSelector:selector returnCode:code contextInfo:context];
    }];
}

// QUIRK: without a certificate there is nothing to show, and the answer is 0. Undocumented; black-box observation on macOS 26.7.3
// (tier 2), for an empty list in a panel. GUESS: the other methods do the same.
- (NSInteger)runModalForTrust:(SecTrustRef)trust showGroup:(BOOL)showGroup
{
    if ([self _isInUse:nil])
        return NSModalResponseCancel;
    _showsGroup = showGroup;
    return [self _loadTrust:trust] ? [self _runModal] : NSModalResponseCancel;
}

- (NSInteger)runModalForCertificates:(NSArray *)certificates showGroup:(BOOL)showGroup
{
    if ([self _isInUse:nil])
        return NSModalResponseCancel;
    _showsGroup = showGroup;
    return [self _loadCertificates:certificates] ? [self _runModal] : NSModalResponseCancel;
}

- (void)beginSheetForWindow:(NSWindow *)window modalDelegate:(id)delegate didEndSelector:(SEL)selector contextInfo:(void *)context certificates:(NSArray *)certificates showGroup:(BOOL)showGroup
{
    if ([self _isInUse:window]) {
        [self _tellDelegate:delegate didEndSelector:selector returnCode:NSModalResponseCancel contextInfo:context];
        return;
    }
    _showsGroup = showGroup;
    if ([self _loadCertificates:certificates])
        [self _beginSheetForWindow:window modalDelegate:delegate didEndSelector:selector contextInfo:context];
    else
        [self _tellDelegate:delegate didEndSelector:selector returnCode:NSModalResponseCancel contextInfo:context];
}

- (void)beginSheetForWindow:(NSWindow *)window modalDelegate:(id)delegate didEndSelector:(SEL)selector contextInfo:(void *)context trust:(SecTrustRef)trust showGroup:(BOOL)showGroup
{
    if ([self _isInUse:window]) {
        [self _tellDelegate:delegate didEndSelector:selector returnCode:NSModalResponseCancel contextInfo:context];
        return;
    }
    _showsGroup = showGroup;
    if ([self _loadTrust:trust])
        [self _beginSheetForWindow:window modalDelegate:delegate didEndSelector:selector contextInfo:context];
    else
        [self _tellDelegate:delegate didEndSelector:selector returnCode:NSModalResponseCancel contextInfo:context];
}

#pragma mark Properties

- (void)setPolicies:(id)policies
{
    if ([policies isKindOfClass:[NSArray class]] && [policies count] == 0)
        policies = nil;
    NSArray *list = policies == nil || [policies isKindOfClass:[NSArray class]] ? [policies copy] : [[NSArray alloc] initWithObjects:policies, nil];
    [_policies release];
    _policies = list;
}

- (NSArray *)policies
{
    if (_policies != nil)
        return [[_policies retain] autorelease];
    return @[[(id)SecPolicyCreateBasicX509() autorelease]];
}

- (void)setDefaultButtonTitle:(NSString *)title
{
    [_defaultButtonTitle autorelease];
    _defaultButtonTitle = [title copy];
}

- (void)setAlternateButtonTitle:(NSString *)title
{
    [_alternateButtonTitle autorelease];
    _alternateButtonTitle = [title copy];
}

// QUIRK: the help button is there from the start, although the documentation says that it is hidden by default. Black-box observation
// on macOS 26.7.3 (tier 2). Test: tests/securityinterface_certificate_panels.m
- (void)setShowsHelp:(BOOL)showsHelp
{
    _hidesHelp = !showsHelp;
}

- (BOOL)showsHelp
{
    return !_hidesHelp;
}

- (void)setHelpAnchor:(NSString *)anchor
{
    [_helpAnchor autorelease];
    _helpAnchor = [anchor copy];
}

- (NSString *)helpAnchor
{
    return _helpAnchor;
}

- (SFCertificateView *)certificateView
{
    return _certificateView;
}

@end
