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

#import <Cocoa/Cocoa.h>
#import <PreferencePanes/PreferencePanes.h>
#import "DPSection.h"
#import "DPSound.h"

// The Darling pane of System Preferences: the settings of Darling that are otherwise reached
// with `defaults write`, grouped in sections. A section's controls read the settings through
// CFPreferences and show the documented default while a key is not set; choosing "Default"
// (or clearing a field) removes the key. A list of the sections on the left selects the one
// shown on the right.
//
// User settings are written when the control changes. System-wide settings (the platform
// identity, the security configuration and what Metal reports) are edited first and written
// by Apply.

static const CGFloat kSidebarWidth = 160;
static const CGFloat kContentWidth = 660;
static const CGFloat kPaneWidth = 10 + kSidebarWidth + 10 + kContentWidth;
static const CGFloat kMargin = 16;
static const CGFloat kLabelWidth = 260;     // the longest title fits on its one line (tests/src/darling_prefpane.m)
static const CGFloat kControlX = 284;
static const CGFloat kControlWidth = 250;
static const CGFloat kHelpWidth = 350;
static const CGFloat kStatusHeight = 30;
static const CGFloat kFooterHeight = 38;    // Apply and Revert below a section that scrolls

@interface DPFlippedView : NSView
@end
@implementation DPFlippedView
- (BOOL)isFlipped { return YES; }
@end

// A control of a setting
@interface DPRow : NSObject
@property (strong) DPSetting *setting;
@property (strong) NSControl *control;
@property (strong) DPSection *section;
@property BOOL perApplication;     // the setting of the application chosen in the Applications section
@end
@implementation DPRow
@end

// The remembered depth of a classic program: what it is, and the button that forgets it
@interface DPRememberedRow : NSObject
@property (strong) DPSetting *setting;
@property (strong) NSTextField *label;
@property (strong) NSButton *button;
@end
@implementation DPRememberedRow
@end

@interface DarlingPreferencePane : NSPreferencePane <NSTableViewDataSource, NSTableViewDelegate, NSTextFieldDelegate> {
    NSTableView *_sidebar;            // the list of sections, on the left
    NSScrollView *_sidebarScroll;
    NSView *_content;                 // holds the view of the selected section
    NSMutableArray<NSView *> *_sectionViews;
    NSInteger _selectedSection;
    CGFloat _maximumViewHeight;       // the room the host has for the pane, 0 without a limit
    NSScrollView *_sectionScroll;     // around the selected section while it is taller than the room
    NSButton *_footerApply, *_footerRevert;   // moved below the scroll view
    CGFloat _footerButtonY;           // where they are in their section
    NSWindow *_observedWindow;        // watched for the focus moving in a section that scrolls
    DPSoundController *_sound;        // the Sound section
    NSTextField *_status;
    NSMutableArray<DPRow *> *_rows;
    // the Classic section: the programs started so far, and the rows of the one chosen
    NSArray<NSArray<NSString *> *> *_classicPrograms;   // @[name, creator], by name
    NSString *_classicCreator;        // the program chosen, nil without any
    NSPopUpButton *_classicPopup;
    DPRow *_classicDepth, *_classicSize, *_classicLook, *_classicFonts;
    DPRememberedRow *_classicRemembered;
    NSMutableArray<NSView *> *_classicViews;            // the chosen program's rows
    CGFloat _classicBaseHeight, _classicRowsHeight;     // the section without them, and theirs
    NSMutableArray<NSNumber *> *_contentHeights;       // by section
    NSMutableDictionary<NSString *, NSMutableDictionary *> *_pending;   // section identifier -> key -> @[setting, value or NSNull]
    NSMutableDictionary<NSString *, NSButton *> *_applyButtons, *_revertButtons;

    NSPopUpButton *_applicationPopup;
    NSTextField *_applicationField;
    NSArray<NSDictionary *> *_installedApplications;
    NSString *_applicationDomain;
}
- (void)handleSystemPreferencesAnchor:(NSString *)anchor;
- (void)setSystemPreferencesMaximumViewHeight:(CGFloat)height;
@end

#pragma mark Section icons

// The icons of the section list are drawn here: a coloured rounded square with a white glyph, 18
// points square, so they look the same on the grey and the accent highlight. (They are not
// template images, which would need the highlight to invert them.)
static const CGFloat kIconSize = 18;

static NSBezierPath *RoundedRect(NSRect r, CGFloat radius)
{
    return [NSBezierPath bezierPathWithRoundedRect:r xRadius:radius yRadius:radius];
}

static void DrawGlyph(NSString *identifier)
{
    NSColor *white = [NSColor whiteColor];
    [white setFill];
    [white setStroke];
    NSBezierPath *p;
    if ([identifier isEqualToString:@"keyboard"]) {
        // three rows of keys
        for (int row = 0; row < 3; row++) {
            for (int k = 0; k < 4; k++) {
                CGFloat x = 3 + k * 3.25 + (row == 1 ? 1.2 : 0);
                if (row == 2 && (k == 0 || k == 3))
                    continue;
                [[NSBezierPath bezierPathWithRect:NSMakeRect(x, 4.5 + row * 3.6, 2.2, 2.2)] fill];
            }
        }
        [[NSBezierPath bezierPathWithRect:NSMakeRect(6, 4.5, 6, 2)] fill];
    } else if ([identifier isEqualToString:@"display"]) {
        p = RoundedRect(NSMakeRect(3, 6.5, 12, 8), 1.2);
        [p setLineWidth:1.4];
        [p stroke];
        [[NSBezierPath bezierPathWithRect:NSMakeRect(6, 3.5, 6, 1.4)] fill];
        [[NSBezierPath bezierPathWithRect:NSMakeRect(8.3, 4.8, 1.4, 1.7)] fill];
    } else if ([identifier isEqualToString:@"files"]) {
        p = [NSBezierPath bezierPath];
        [p moveToPoint:NSMakePoint(3, 4)];
        [p lineToPoint:NSMakePoint(3, 14)];
        [p lineToPoint:NSMakePoint(7.5, 14)];
        [p lineToPoint:NSMakePoint(9, 12)];
        [p lineToPoint:NSMakePoint(15, 12)];
        [p lineToPoint:NSMakePoint(15, 4)];
        [p closePath];
        [p fill];
    } else if ([identifier isEqualToString:@"graphics"]) {
        // a chip: a square with pins
        [[NSBezierPath bezierPathWithRect:NSMakeRect(5.5, 5.5, 7, 7)] fill];
        p = [NSBezierPath bezierPath];
        [p setLineWidth:1.2];
        for (int i = 0; i < 3; i++) {
            CGFloat c = 6.8 + i * 2.2;
            [p moveToPoint:NSMakePoint(c, 3.5)]; [p lineToPoint:NSMakePoint(c, 5.5)];
            [p moveToPoint:NSMakePoint(c, 12.5)]; [p lineToPoint:NSMakePoint(c, 14.5)];
            [p moveToPoint:NSMakePoint(3.5, c)]; [p lineToPoint:NSMakePoint(5.5, c)];
            [p moveToPoint:NSMakePoint(12.5, c)]; [p lineToPoint:NSMakePoint(14.5, c)];
        }
        [p stroke];
    } else if ([identifier isEqualToString:@"identity"]) {
        // a card with a head and two lines
        p = RoundedRect(NSMakeRect(2.5, 4.5, 13, 9), 1.5);
        [p setLineWidth:1.2];
        [p stroke];
        [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(4.5, 8.2, 3.4, 3.4)] fill];
        [[NSBezierPath bezierPathWithRect:NSMakeRect(9.5, 9.8, 4, 1.2)] fill];
        [[NSBezierPath bezierPathWithRect:NSMakeRect(9.5, 7.4, 4, 1.2)] fill];
    } else if ([identifier isEqualToString:@"security"]) {
        // a padlock
        p = [NSBezierPath bezierPath];
        [p setLineWidth:1.5];
        [p appendBezierPathWithArcWithCenter:NSMakePoint(9, 10.5) radius:3 startAngle:0 endAngle:180];
        [p stroke];
        [RoundedRect(NSMakeRect(4.5, 3.8, 9, 6.6), 1.2) fill];
    } else if ([identifier isEqualToString:@"sound"]) {
        // a loudspeaker with two sound waves
        p = [NSBezierPath bezierPath];
        [p moveToPoint:NSMakePoint(3.5, 7)];
        [p lineToPoint:NSMakePoint(6.5, 7)];
        [p lineToPoint:NSMakePoint(10, 4)];
        [p lineToPoint:NSMakePoint(10, 14)];
        [p lineToPoint:NSMakePoint(6.5, 11)];
        [p lineToPoint:NSMakePoint(3.5, 11)];
        [p closePath];
        [p fill];
        p = [NSBezierPath bezierPath];
        [p setLineWidth:1.2];
        [p appendBezierPathWithArcWithCenter:NSMakePoint(10, 9) radius:3 startAngle:-45 endAngle:45];
        [p stroke];
        p = [NSBezierPath bezierPath];
        [p setLineWidth:1.2];
        [p appendBezierPathWithArcWithCenter:NSMakePoint(10, 9) radius:5.2 startAngle:-45 endAngle:45];
        [p stroke];
    } else if ([identifier isEqualToString:@"classic"]) {
        // a compact computer: the case, its screen and the slot under it
        p = RoundedRect(NSMakeRect(4.5, 2.5, 9, 13), 1.5);
        [p setLineWidth:1.3];
        [p stroke];
        [[NSBezierPath bezierPathWithRect:NSMakeRect(6.3, 8.3, 5.4, 5)] fill];
        [[NSBezierPath bezierPathWithRect:NSMakeRect(9.5, 4.8, 2.5, 1)] fill];
    } else if ([identifier isEqualToString:@"metal"]) {
        // bars of a chart
        [[NSBezierPath bezierPathWithRect:NSMakeRect(3.5, 4, 3, 5)] fill];
        [[NSBezierPath bezierPathWithRect:NSMakeRect(7.5, 4, 3, 9)] fill];
        [[NSBezierPath bezierPathWithRect:NSMakeRect(11.5, 4, 3, 7)] fill];
    } else {
        // applications: a grid of four squares
        [RoundedRect(NSMakeRect(3.5, 3.5, 5, 5), 1) fill];
        [RoundedRect(NSMakeRect(9.5, 3.5, 5, 5), 1) fill];
        [RoundedRect(NSMakeRect(3.5, 9.5, 5, 5), 1) fill];
        [RoundedRect(NSMakeRect(9.5, 9.5, 5, 5), 1) fill];
    }
}

static NSImage *DrawIconForSection(NSString *identifier)
{
    NSDictionary *colors = @{
        @"keyboard": [NSColor colorWithCalibratedRed:0.55 green:0.56 blue:0.60 alpha:1],
        @"display": [NSColor colorWithCalibratedRed:0.22 green:0.47 blue:0.90 alpha:1],
        @"files": [NSColor colorWithCalibratedRed:0.93 green:0.62 blue:0.13 alpha:1],
        @"graphics": [NSColor colorWithCalibratedRed:0.20 green:0.62 blue:0.36 alpha:1],
        @"identity": [NSColor colorWithCalibratedRed:0.55 green:0.35 blue:0.78 alpha:1],
        @"security": [NSColor colorWithCalibratedRed:0.82 green:0.25 blue:0.25 alpha:1],
        @"sound": [NSColor colorWithCalibratedRed:0.86 green:0.33 blue:0.55 alpha:1],
        @"metal": [NSColor colorWithCalibratedRed:0.18 green:0.58 blue:0.66 alpha:1],
        @"classic": [NSColor colorWithCalibratedRed:0.48 green:0.42 blue:0.36 alpha:1],
        @"applications": [NSColor colorWithCalibratedRed:0.90 green:0.42 blue:0.20 alpha:1],
    };
    NSImage *image = [[NSImage alloc] initWithSize:NSMakeSize(kIconSize, kIconSize)];
    [image lockFocus];
    [colors[identifier] ?: [NSColor grayColor] setFill];
    [RoundedRect(NSMakeRect(0.5, 0.5, kIconSize - 1, kIconSize - 1), 4) fill];
    DrawGlyph(identifier);
    [image unlockFocus];
    return image;
}

static NSImage *IconForSection(NSString *identifier)
{
    static NSMutableDictionary *icons;
    if (icons == nil)
        icons = [NSMutableDictionary dictionary];
    if (icons[identifier] == nil)
        icons[identifier] = DrawIconForSection(identifier);
    return icons[identifier];
}

// The cell of the list: the section's icon, then its title.
@interface DPSidebarCell : NSTextFieldCell {
    NSImage *_icon;
}
@end

@implementation DPSidebarCell
- (NSImage *)image { return _icon; }
- (void)setImage:(NSImage *)image { _icon = image; }

- (id)copyWithZone:(NSZone *)zone
{
    DPSidebarCell *copy = [super copyWithZone:zone];
    copy->_icon = _icon;
    return copy;
}

- (void)drawInteriorWithFrame:(NSRect)frame inView:(NSView *)view
{
    NSRect text = frame;
    if (_icon != nil) {
        NSRect icon = NSMakeRect(frame.origin.x + 6, frame.origin.y + floor((frame.size.height - kIconSize) / 2), kIconSize, kIconSize);
        [_icon drawInRect:icon fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
        text.origin.x += 6 + kIconSize + 4;
        text.size.width -= 6 + kIconSize + 4;
    }
    [super drawInteriorWithFrame:text inView:view];
}
@end

@implementation DarlingPreferencePane

#pragma mark Building the view

static NSTextField *MakeLabel(NSString *text, NSRect frame, NSFont *font, NSColor *color, NSTextAlignment alignment)
{
    NSTextField *label = [[NSTextField alloc] initWithFrame:frame];
    [label setStringValue:text ?: @""];
    [label setBezeled:NO];
    [label setBordered:NO];
    [label setDrawsBackground:NO];
    [label setEditable:NO];
    [label setSelectable:NO];
    [label setFont:font];
    [label setTextColor:color];
    [label setAlignment:alignment];
    return label;
}

static CGFloat HeightOfText(NSString *text, NSFont *font, CGFloat width)
{
    NSRect box = [text boundingRectWithSize:NSMakeSize(width, 10000)
                                    options:NSStringDrawingUsesLineFragmentOrigin
                                 attributes:@{ NSFontAttributeName: font }];
    return ceil(box.size.height) + 2;
}

// Adds wrapped small text to the view at y, returns the y below it.
- (CGFloat)addCaption:(NSString *)text toView:(NSView *)view x:(CGFloat)x y:(CGFloat)y width:(CGFloat)width
{
    NSFont *font = [NSFont systemFontOfSize:[NSFont smallSystemFontSize]];
    // the text cell wraps a few points inside its frame
    CGFloat height = HeightOfText(text, font, width - 8) + 4;
    NSTextField *label = MakeLabel(text, NSMakeRect(x, y, width, height), font, [NSColor grayColor], NSTextAlignmentLeft);
    [[label cell] setWraps:YES];
    [view addSubview:label];
    return y + height;
}

- (DPRow *)addRowForSetting:(DPSetting *)setting section:(DPSection *)section perApplication:(BOOL)perApplication
                     toView:(NSView *)view y:(CGFloat *)yPointer
{
    CGFloat y = *yPointer;
    DPRow *row = [[DPRow alloc] init];
    row.setting = setting;
    row.section = section;
    row.perApplication = perApplication;

    NSFont *font = [NSFont systemFontOfSize:[NSFont systemFontSize]];
    [view addSubview:MakeLabel([setting.title stringByAppendingString:@":"], NSMakeRect(kMargin, y + 3, kLabelWidth, 17),
                               font, [NSColor controlTextColor], NSTextAlignmentRight)];

    CGFloat controlHeight = 22;
    if (setting.kind == DPKindBool || setting.kind == DPKindChoice) {
        NSPopUpButton *popup = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(kControlX, y, kControlWidth, controlHeight) pullsDown:NO];
        NSMutableArray *titles = [[setting popupTitles] mutableCopy];
        if (perApplication)
            titles[0] = NSLocalizedString(@"Same as for all applications", nil);
        [popup addItemsWithTitles:titles];
        [popup setTarget:self];
        [popup setAction:@selector(popupChanged:)];
        row.control = popup;
    } else {
        NSTextField *field = [[NSTextField alloc] initWithFrame:NSMakeRect(kControlX, y, setting.unit != nil ? 170 : kControlWidth, controlHeight)];
        [field setEditable:YES];
        [field setBezeled:YES];
        [field setDelegate:self];
        [[field cell] setPlaceholderString:setting.placeholder ?: setting.defaultText];
        row.control = field;
        if (setting.unit != nil)
            [view addSubview:MakeLabel(setting.unit, NSMakeRect(kControlX + 176, y + 3, 60, 17), font, [NSColor grayColor], NSTextAlignmentLeft)];
    }
    [row.control setTag:(NSInteger)[_rows count]];
    [row.control setToolTip:setting.key];
    [view addSubview:row.control];
    [_rows addObject:row];

    y += controlHeight + 3;
    if ([setting.help length] != 0 && !perApplication)
        y = [self addCaption:setting.help toView:view x:kControlX y:y width:kHelpWidth];
    *yPointer = y + 12;
    return row;
}

- (NSView *)viewForSection:(DPSection *)section
{
    if ([section.identifier isEqualToString:@"sound"]) {
        _sound = [[DPSoundController alloc] init];
        return [_sound viewWithWidth:kContentWidth];
    }
    NSView *view = [[DPFlippedView alloc] initWithFrame:NSMakeRect(0, 0, kContentWidth, 100)];
    CGFloat y = 12;
    CGFloat fullWidth = kContentWidth - 2 * kMargin;
    y = [self addCaption:section.note toView:view x:kMargin y:y width:fullWidth] + 14;

    for (DPSetting *setting in section.userSettings)
        [self addRowForSetting:setting section:section perApplication:NO toView:view y:&y];

    if ([section.identifier isEqualToString:@"applications"])
        [self addApplicationControlsToView:view section:section y:&y];
    if ([section.identifier isEqualToString:@"classic"])
        [self addClassicProgramsToView:view section:section y:&y];

    if ([section.systemSettings count] != 0) {
        if ([section.userSettings count] != 0) {
            NSBox *line = [[NSBox alloc] initWithFrame:NSMakeRect(kMargin, y, fullWidth, 1)];
            [line setBoxType:NSBoxSeparator];
            [view addSubview:line];
            y += 12;
        }
        if ([section.systemNote length] != 0)
            y = [self addCaption:section.systemNote toView:view x:kMargin y:y width:fullWidth] + 14;
        for (DPSetting *setting in section.systemSettings)
            [self addRowForSetting:setting section:section perApplication:NO toView:view y:&y];

        NSButton *apply = [[NSButton alloc] initWithFrame:NSMakeRect(kContentWidth - kMargin - 90, y, 90, 26)];
        [apply setTitle:NSLocalizedString(@"Apply", nil)];
        [apply setBezelStyle:NSBezelStyleRounded];
        [apply setTarget:self];
        [apply setAction:@selector(apply:)];
        [apply setEnabled:NO];
        [apply setToolTip:section.identifier];
        [view addSubview:apply];
        _applyButtons[section.identifier] = apply;

        NSButton *revert = [[NSButton alloc] initWithFrame:NSMakeRect(kContentWidth - kMargin - 90 - 100, y, 90, 26)];
        [revert setTitle:NSLocalizedString(@"Revert", nil)];
        [revert setBezelStyle:NSBezelStyleRounded];
        [revert setTarget:self];
        [revert setAction:@selector(revert:)];
        [revert setEnabled:NO];
        [revert setToolTip:section.identifier];
        [view addSubview:revert];
        _revertButtons[section.identifier] = revert;
        y += 26 + 12;
    }

    [view setFrameSize:NSMakeSize(kContentWidth, y + 4)];
    return view;
}

#pragma mark Applications section

static NSString *DisplayNameOfBundle(NSBundle *bundle, NSString *path)
{
    for (NSString *key in @[ @"CFBundleDisplayName", @"CFBundleName" ]) {
        id name = [bundle objectForInfoDictionaryKey:key];
        if ([name isKindOfClass:[NSString class]] && [name length] != 0)
            return name;
    }
    return [[path lastPathComponent] stringByDeletingPathExtension];
}

// The applications of the usual folders, by name. (The user can type a bundle identifier for
// anything else.)
- (NSArray<NSDictionary *> *)scanInstalledApplications
{
    NSMutableArray *found = [NSMutableArray array];
    NSMutableSet *seen = [NSMutableSet set];
    NSFileManager *fm = [NSFileManager defaultManager];
    NSArray *folders = @[ @"/Applications", @"/Applications/Utilities", @"/System/Applications",
                          [NSHomeDirectory() stringByAppendingPathComponent:@"Applications"] ];
    for (NSString *folder in folders) {
        for (NSString *name in [fm contentsOfDirectoryAtPath:folder error:nil]) {
            if (![[name pathExtension] isEqualToString:@"app"])
                continue;
            NSString *path = [folder stringByAppendingPathComponent:name];
            NSBundle *bundle = [NSBundle bundleWithPath:path];
            NSString *identifier = [bundle bundleIdentifier];
            if ([identifier length] == 0 || [seen containsObject:identifier])
                continue;
            [seen addObject:identifier];
            [found addObject:@{ @"name": DisplayNameOfBundle(bundle, path), @"identifier": identifier }];
        }
    }
    [found sortUsingComparator:^NSComparisonResult(NSDictionary *a, NSDictionary *b) {
        return [a[@"name"] caseInsensitiveCompare:b[@"name"]];
    }];
    return found;
}

- (void)addApplicationControlsToView:(NSView *)view section:(DPSection *)section y:(CGFloat *)yPointer
{
    CGFloat y = *yPointer;
    CGFloat fullWidth = kContentWidth - 2 * kMargin;
    NSBox *line = [[NSBox alloc] initWithFrame:NSMakeRect(kMargin, y, fullWidth, 1)];
    [line setBoxType:NSBoxSeparator];
    [view addSubview:line];
    y += 12;
    y = [self addCaption:NSLocalizedString(@"An application's own value wins over the settings for all applications. Choose an application, or type the bundle identifier of any application, and give it values of its own; \"Same as for all applications\" removes them again.", nil)
                  toView:view x:kMargin y:y width:fullWidth] + 12;

    NSFont *font = [NSFont systemFontOfSize:[NSFont systemFontSize]];
    [view addSubview:MakeLabel(NSLocalizedString(@"Application:", nil), NSMakeRect(kMargin, y + 3, kLabelWidth, 17), font, [NSColor controlTextColor], NSTextAlignmentRight)];
    _applicationPopup = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(kControlX, y, kControlWidth + 60, 22) pullsDown:NO];
    _installedApplications = [self scanInstalledApplications];
    [_applicationPopup addItemWithTitle:NSLocalizedString(@"Choose an application…", nil)];
    for (NSDictionary *app in _installedApplications)
        [_applicationPopup addItemWithTitle:[NSString stringWithFormat:@"%@ (%@)", app[@"name"], app[@"identifier"]]];
    [_applicationPopup setTarget:self];
    [_applicationPopup setAction:@selector(applicationChosen:)];
    [view addSubview:_applicationPopup];
    y += 22 + 8;

    [view addSubview:MakeLabel(NSLocalizedString(@"Bundle identifier:", nil), NSMakeRect(kMargin, y + 3, kLabelWidth, 17), font, [NSColor controlTextColor], NSTextAlignmentRight)];
    _applicationField = [[NSTextField alloc] initWithFrame:NSMakeRect(kControlX, y, kControlWidth + 60, 22)];
    [[_applicationField cell] setPlaceholderString:@"com.example.Application"];
    [_applicationField setDelegate:self];
    [_applicationField setToolTip:@"ApplicationIdentifier"];
    [view addSubview:_applicationField];
    y += 22 + 14;

    for (DPSetting *setting in [DPSection applicationSettings]) {
        DPRow *row = [self addRowForSetting:setting section:section perApplication:YES toView:view y:&y];
        [row.control setEnabled:NO];
    }
    *yPointer = y;
}

#pragma mark Classic section

// The classic programs started so far, as the classic launcher records them (ClassicKnownPrograms:
// creator code -> the name of the program's file), by name.
- (NSArray<NSArray<NSString *> *> *)knownClassicPrograms
{
    CFStringRef domain = CFSTR("org.darlinghq.classic");
    CFPreferencesAppSynchronize(domain);
    id list = CFBridgingRelease(CFPreferencesCopyAppValue(CFSTR("ClassicKnownPrograms"), domain));
    NSMutableArray *programs = [NSMutableArray array];
    if (![list isKindOfClass:[NSDictionary class]])
        return programs;
    for (id creator in list) {
        id name = list[creator];
        // a creator code is four printable characters, as the launcher makes keys of it
        if (![creator isKindOfClass:[NSString class]] || [creator length] != 4 || ![name isKindOfClass:[NSString class]])
            continue;
        [programs addObject:@[ name, creator ]];
    }
    [programs sortUsingComparator:^NSComparisonResult(NSArray *a, NSArray *b) {
        NSComparisonResult byName = [a[0] caseInsensitiveCompare:b[0]];
        return byName != NSOrderedSame ? byName : [a[1] compare:b[1]];
    }];
    return programs;
}

- (void)addRememberedDepth:(DPSetting *)setting toView:(NSView *)view y:(CGFloat *)yPointer
{
    NSFont *font = [NSFont systemFontOfSize:[NSFont systemFontSize]];
    CGFloat y = *yPointer;
    DPRememberedRow *row = [[DPRememberedRow alloc] init];
    row.setting = setting;
    [view addSubview:MakeLabel([setting.title stringByAppendingString:@":"], NSMakeRect(kMargin, y + 3, kLabelWidth, 17),
                               font, [NSColor grayColor], NSTextAlignmentRight)];
    row.label = MakeLabel(nil, NSMakeRect(kControlX, y + 3, 160, 17), font, [NSColor controlTextColor], NSTextAlignmentLeft);
    [view addSubview:row.label];
    row.button = [[NSButton alloc] initWithFrame:NSMakeRect(kControlX + 164, y - 2, 86, 26)];
    [row.button setTitle:NSLocalizedString(@"Forget", nil)];
    [row.button setBezelStyle:NSBezelStyleRounded];
    [row.button setFont:font];
    [row.button setTarget:self];
    [row.button setAction:@selector(forgetRememberedDepth:)];
    [view addSubview:row.button];
    _classicRemembered = row;
    *yPointer = y + 22 + 3 + 12;
}

- (void)refreshRememberedRow:(DPRememberedRow *)row
{
    NSInteger index = [row.setting popupIndexForValue:[row.setting storedValueInDomain:row.setting.domain]];
    [row.label setStringValue:[row.setting popupTitles][index]];
    [row.button setEnabled:index != 0];
}

- (void)forgetRememberedDepth:(NSButton *)sender
{
    BOOL written = [_classicRemembered.setting writeUserValue:nil toDomain:_classicRemembered.setting.domain];
    [self refreshRememberedRow:_classicRemembered];
    [self say:written ? NSLocalizedString(@"The remembered colours are forgotten.", nil)
                      : NSLocalizedString(@"The remembered colours could not be forgotten.", nil) error:!written];
}

// One popup of the programs, and below it the settings of the program chosen there.
- (void)addClassicProgramsToView:(NSView *)view section:(DPSection *)section y:(CGFloat *)yPointer
{
    CGFloat y = *yPointer;
    CGFloat fullWidth = kContentWidth - 2 * kMargin;
    NSBox *line = [[NSBox alloc] initWithFrame:NSMakeRect(kMargin, y, fullWidth, 1)];
    [line setBoxType:NSBoxSeparator];
    [view addSubview:line];
    y += 12;
    y = [self addCaption:NSLocalizedString(@"A program's own depth, size, controls and fonts win over the settings for all programs. The popup lists the classic programs started so far, with their creator codes. A program that switches the colours of the screen itself starts with those colours the next time, unless a depth is set here; Forget makes it start as it did at first.", nil)
                  toView:view x:kMargin y:y width:fullWidth] + 12;

    NSFont *font = [NSFont systemFontOfSize:[NSFont systemFontSize]];
    [view addSubview:MakeLabel(NSLocalizedString(@"Program:", nil), NSMakeRect(kMargin, y + 3, kLabelWidth, 17), font, [NSColor controlTextColor], NSTextAlignmentRight)];
    _classicPopup = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(kControlX, y, kControlWidth + 60, 22) pullsDown:NO];
    [_classicPopup setTarget:self];
    [_classicPopup setAction:@selector(classicProgramChosen:)];
    [_classicPopup setToolTip:@"ClassicProgram"];
    [view addSubview:_classicPopup];
    y += 22 + 14;
    _classicBaseHeight = y + 4;

    // the rows are made for no program yet: -chooseClassicProgram gives them their settings
    NSUInteger first = [[view subviews] count];
    CGFloat top = y;
    _classicDepth = [self addRowForSetting:[DPSection classicDepthSettingForCreator:@"????" title:NSLocalizedString(@"Screen depth", nil)]
                                   section:section perApplication:NO toView:view y:&y];
    [self addRememberedDepth:[DPSection classicRememberedDepthForCreator:@"????"] toView:view y:&y];
    _classicSize = [self addRowForSetting:[DPSection classicSizeSettingForCreator:@"????" title:NSLocalizedString(@"Screen size", nil)]
                                  section:section perApplication:NO toView:view y:&y];
    _classicLook = [self addRowForSetting:[DPSection classicControlLookSettingForCreator:@"????" title:NSLocalizedString(@"Controls", nil)]
                                  section:section perApplication:NO toView:view y:&y];
    _classicFonts = [self addRowForSetting:[DPSection classicFontsSettingForCreator:@"????" title:NSLocalizedString(@"Fonts", nil)]
                                   section:section perApplication:NO toView:view y:&y];
    _classicViews = [[[view subviews] subarrayWithRange:NSMakeRange(first, [[view subviews] count] - first)] mutableCopy];
    _classicRowsHeight = y - top;
    *yPointer = y;
    [self listClassicPrograms];
}

- (BOOL)classicProgramHasOwnSettings:(NSString *)creator
{
    DPSetting *depth = [DPSection classicDepthSettingForCreator:creator title:nil];
    DPSetting *size = [DPSection classicSizeSettingForCreator:creator title:nil];
    DPSetting *look = [DPSection classicControlLookSettingForCreator:creator title:nil];
    DPSetting *fonts = [DPSection classicFontsSettingForCreator:creator title:nil];
    return [depth storedValueInDomain:depth.domain] != nil || [size storedValueInDomain:size.domain] != nil ||
        [look storedValueInDomain:look.domain] != nil || [fonts storedValueInDomain:fonts.domain] != nil;
}

- (NSString *)classicTitleForProgram:(NSArray<NSString *> *)program
{
    NSString *title = [NSString stringWithFormat:@"%@ (%@)", program[0], program[1]];
    if ([self classicProgramHasOwnSettings:program[1]])
        title = [NSString stringWithFormat:NSLocalizedString(@"%@ (own settings)", nil), title];
    return title;
}

- (void)markClassicPrograms
{
    for (NSUInteger i = 0; i < [_classicPrograms count]; i++)
        [[_classicPopup itemAtIndex:i] setTitle:[self classicTitleForProgram:_classicPrograms[i]]];
    [_classicPopup synchronizeTitleAndSelectedItem];
}

// Reads the list of programs, keeping the chosen one; the first is chosen when there is none.
- (void)listClassicPrograms
{
    _classicPrograms = [self knownClassicPrograms];
    [_classicPopup removeAllItems];
    NSInteger chosen = 0;
    for (NSUInteger i = 0; i < [_classicPrograms count]; i++) {
        // the creator codes make the titles differ, so no item replaces another
        [_classicPopup addItemWithTitle:[self classicTitleForProgram:_classicPrograms[i]]];
        if ([_classicPrograms[i][1] isEqualToString:_classicCreator])
            chosen = (NSInteger)i;
    }
    BOOL any = [_classicPrograms count] != 0;
    if (!any)
        [_classicPopup addItemWithTitle:NSLocalizedString(@"No classic programs started yet", nil)];
    [_classicPopup selectItemAtIndex:chosen];
    [_classicPopup setEnabled:any];
    for (NSView *view in _classicViews)
        [view setHidden:!any];
    [self chooseClassicProgram:any ? _classicPrograms[chosen] : nil];
}

- (void)chooseClassicProgram:(NSArray<NSString *> *)program
{
    _classicCreator = program[1];
    if (program == nil)
        return;
    NSString *title = [NSString stringWithFormat:@"%@ (%@)", program[0], program[1]];
    _classicDepth.setting = [DPSection classicDepthSettingForCreator:program[1] title:title];
    _classicSize.setting = [DPSection classicSizeSettingForCreator:program[1]
                                                             title:[NSString stringWithFormat:NSLocalizedString(@"%@ size", nil), title]];
    _classicLook.setting = [DPSection classicControlLookSettingForCreator:program[1]
        title:NSLocalizedString(@"Controls", nil)];
    _classicFonts.setting = [DPSection classicFontsSettingForCreator:program[1] title:NSLocalizedString(@"Fonts", nil)];
    _classicRemembered.setting = [DPSection classicRememberedDepthForCreator:program[1]];
    [_classicDepth.control setToolTip:_classicDepth.setting.key];
    [_classicSize.control setToolTip:_classicSize.setting.key];
    [_classicLook.control setToolTip:_classicLook.setting.key];
    [_classicFonts.control setToolTip:_classicFonts.setting.key];
    [_classicRemembered.label setToolTip:_classicRemembered.setting.key];
    [_classicRemembered.button setToolTip:[_classicRemembered.setting.key stringByAppendingString:@" forget"]];
    [self refreshRow:_classicDepth];
    [self refreshRow:_classicSize];
    [self refreshRow:_classicLook];
    [self refreshRow:_classicFonts];
    [self refreshRememberedRow:_classicRemembered];
}

- (void)classicProgramChosen:(id)sender
{
    NSInteger index = [_classicPopup indexOfSelectedItem];
    if (index >= 0 && index < (NSInteger)[_classicPrograms count])
        [self chooseClassicProgram:_classicPrograms[index]];
    [self say:@"" error:NO];
}

// The Classic section is shorter while there is no program to show settings for.
- (void)sizeClassicSection
{
    NSArray *sections = [DPSection allSections];
    for (NSUInteger i = 0; i < [sections count] && i < [_contentHeights count]; i++) {
        if (![[sections[i] identifier] isEqualToString:@"classic"])
            continue;
        CGFloat height = _classicBaseHeight + ([_classicPrograms count] != 0 ? _classicRowsHeight : 0);
        if (height == [_contentHeights[i] doubleValue])
            return;
        if (_selectedSection == (NSInteger)i)
            [self removeSectionView];
        _contentHeights[i] = @(height);
        [_sectionViews[i] setFrameSize:NSMakeSize(kContentWidth, height)];
        if (_selectedSection == (NSInteger)i)
            [self layoutSection];
    }
}

- (NSString *)validBundleIdentifier:(NSString *)text
{
    NSString *trimmed = [text stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
    NSMutableCharacterSet *allowed = [NSMutableCharacterSet alphanumericCharacterSet];
    [allowed addCharactersInString:@".-_"];
    if ([trimmed length] == 0 || [trimmed rangeOfCharacterFromSet:[allowed invertedSet]].location != NSNotFound)
        return nil;
    return trimmed;
}

- (void)selectApplicationDomain:(NSString *)domain
{
    _applicationDomain = [domain copy];
    for (DPRow *row in _rows) {
        if (!row.perApplication)
            continue;
        [row.control setEnabled:domain != nil];
        [self refreshRow:row];
    }
}

- (void)applicationChosen:(id)sender
{
    NSInteger index = [_applicationPopup indexOfSelectedItem];
    if (index <= 0) {
        [_applicationField setStringValue:@""];
        [self selectApplicationDomain:nil];
        return;
    }
    NSString *identifier = _installedApplications[index - 1][@"identifier"];
    [_applicationField setStringValue:identifier];
    [self selectApplicationDomain:identifier];
}

#pragma mark Showing values

- (id)pendingValueForRow:(DPRow *)row found:(BOOL *)found
{
    NSArray *change = _pending[row.section.identifier][row.setting.key];
    *found = change != nil;
    id value = change[1];
    return value == [NSNull null] ? nil : value;
}

- (id)valueShownForRow:(DPRow *)row
{
    if (row.setting.scope == DPScopeSystem) {
        BOOL pending;
        id value = [self pendingValueForRow:row found:&pending];
        if (pending)
            return value;
    }
    NSString *domain = row.perApplication ? _applicationDomain : row.setting.domain;
    if (domain == nil)
        return nil;
    id value = [row.setting storedValueInDomain:domain];
    if (value == nil && [row.setting.key isEqualToString:@"DarlingMenuBarStyle"]) {
        // the older boolean DarlingInWindowMenuBar means "window" while no style is set
        DPSetting *legacy = [DPSetting settingWithKey:@"DarlingInWindowMenuBar" domain:row.setting.domain kind:DPKindBool
                                                scope:DPScopeUser title:nil help:nil defaultText:nil];
        id old = [legacy storedValueInDomain:domain];
        if ([legacy popupIndexForValue:old] == 1)
            return @"window";
    }
    return value;
}

- (void)refreshRow:(DPRow *)row
{
    id value = [self valueShownForRow:row];
    DPSetting *setting = row.setting;
    if ([row.control isKindOfClass:[NSPopUpButton class]])
        [(NSPopUpButton *)row.control selectItemAtIndex:[setting popupIndexForValue:value]];
    else
        [row.control setStringValue:[setting textForValue:value]];
}

- (void)refreshAll
{
    for (DPRow *row in _rows)
        [self refreshRow:row];
    if (_classicCreator != nil) {
        [self refreshRememberedRow:_classicRemembered];
        [self markClassicPrograms];
    }
    for (NSString *identifier in _applyButtons) {
        BOOL dirty = [_pending[identifier] count] != 0;
        [_applyButtons[identifier] setEnabled:dirty];
        [_revertButtons[identifier] setEnabled:dirty];
    }
}

- (void)say:(NSString *)text error:(BOOL)error
{
    [_status setStringValue:text ?: @""];
    [_status setTextColor:error ? [NSColor redColor] : [NSColor grayColor]];
}

#pragma mark Changing values

static BOOL ValuesEqual(id a, id b)
{
    return a == b || (a != nil && b != nil && [a isEqual:b]);
}

- (void)userChangedRow:(DPRow *)row toValue:(id)value
{
    DPSetting *setting = row.setting;
    if (setting.scope == DPScopeSystem) {
        // edited, written by Apply; a value that equals what is stored is no change
        NSMutableDictionary *changes = _pending[row.section.identifier];
        id stored = [setting storedValueInDomain:nil];
        if (ValuesEqual(value, stored))
            [changes removeObjectForKey:setting.key];
        else
            changes[setting.key] = @[ setting, value ?: [NSNull null] ];
        BOOL dirty = [changes count] != 0;
        [_applyButtons[row.section.identifier] setEnabled:dirty];
        [_revertButtons[row.section.identifier] setEnabled:dirty];
        [self say:dirty ? NSLocalizedString(@"Click Apply to write the changes.", nil) : @"" error:NO];
        return;
    }

    NSString *domain = row.perApplication ? _applicationDomain : setting.domain;
    if (domain == nil)
        return;
    BOOL written = [setting writeUserValue:value toDomain:domain];
    if ([setting.key isEqualToString:@"DarlingMenuBarStyle"]) {
        // a choice replaces the older boolean, which would otherwise keep acting as "window"
        DPSetting *legacy = [DPSetting settingWithKey:@"DarlingInWindowMenuBar" domain:setting.domain kind:DPKindBool
                                                scope:DPScopeUser title:nil help:nil defaultText:nil];
        written = [legacy writeUserValue:nil toDomain:domain] && written;
    }
    [self refreshRow:row];
    if (row == _classicDepth || row == _classicSize || row == _classicLook || row == _classicFonts)
        [self markClassicPrograms];
    if (written)
        [self say:[NSString stringWithFormat:NSLocalizedString(@"%@ saved. It applies to applications started from now on.", nil), setting.title] error:NO];
    else
        [self say:[NSString stringWithFormat:NSLocalizedString(@"%@ could not be saved.", nil), setting.title] error:YES];
}

- (DPRow *)rowOfControl:(id)control
{
    NSInteger tag = [control tag];
    return tag >= 0 && tag < (NSInteger)[_rows count] ? _rows[tag] : nil;
}

- (void)popupChanged:(NSPopUpButton *)sender
{
    DPRow *row = [self rowOfControl:sender];
    if (row == nil)
        return;
    [self userChangedRow:row toValue:[row.setting valueForPopupIndex:[sender indexOfSelectedItem]]];
}

- (void)controlTextDidEndEditing:(NSNotification *)notification
{
    NSTextField *field = [notification object];
    if (field == _applicationField) {
        NSString *typed = [field stringValue];
        NSString *identifier = [typed length] != 0 ? [self validBundleIdentifier:typed] : nil;
        if ([typed length] != 0 && identifier == nil) {
            [self say:NSLocalizedString(@"A bundle identifier has letters, digits, dots, dashes and underscores only.", nil) error:YES];
            return;
        }
        [_applicationPopup selectItemAtIndex:0];
        for (NSUInteger i = 0; i < [_installedApplications count]; i++)
            if ([_installedApplications[i][@"identifier"] isEqualToString:identifier])
                [_applicationPopup selectItemAtIndex:i + 1];
        [self selectApplicationDomain:identifier];
        return;
    }

    DPRow *row = [self rowOfControl:field];
    if (row == nil)
        return;
    NSString *problem = nil;
    id value = [row.setting valueForText:[field stringValue] error:&problem];
    if (problem != nil) {
        [self say:[NSString stringWithFormat:@"%@: %@", row.setting.title, problem] error:YES];
        [self refreshRow:row];
        return;
    }
    if (!ValuesEqual(value, [self valueShownForRow:row]))
        [self userChangedRow:row toValue:value];
    [self refreshRow:row];
}

#pragma mark Apply and Revert

- (NSString *)sectionIdentifierOfButton:(NSButton *)button
{
    return [button toolTip];
}

- (id)effectiveValueOfKey:(NSString *)key inSection:(DPSection *)section
{
    for (DPSetting *setting in section.systemSettings) {
        if (![setting.key isEqualToString:key])
            continue;
        NSArray *change = _pending[section.identifier][key];
        if (change != nil)
            return change[1] == [NSNull null] ? nil : change[1];
        return [setting storedValueInDomain:nil];
    }
    return nil;
}

- (void)apply:(NSButton *)sender
{
    NSString *identifier = [self sectionIdentifierOfButton:sender];
    DPSection *section = nil;
    for (DPSection *candidate in [DPSection allSections])
        if ([candidate.identifier isEqualToString:identifier])
            section = candidate;
    NSDictionary *changes = _pending[identifier];
    if (section == nil || [changes count] == 0)
        return;

    // a field that is still being edited gives up its text first
    [[[self mainView] window] makeFirstResponder:[[self mainView] window]];

    // darling-prefsd refuses the whole domain when the two differ
    NSString *platform = [self effectiveValueOfKey:@"PlatformUUID" inSection:section];
    NSString *udid = [self effectiveValueOfKey:@"ProvisioningUDID" inSection:section];
    if (platform != nil && udid != nil && [platform caseInsensitiveCompare:udid] != NSOrderedSame) {
        [self say:NSLocalizedString(@"The provisioning UDID must equal the platform UUID. Nothing was written.", nil) error:YES];
        return;
    }

    NSMutableArray *ordered = [NSMutableArray array];
    for (DPSetting *setting in section.systemSettings)
        if (changes[setting.key] != nil)
            [ordered addObject:changes[setting.key]];

    NSString *failure = nil;
    BOOL success = [DPSetting applySystemChanges:ordered error:&failure];
    // what was written is no longer pending
    NSMutableDictionary *remaining = _pending[identifier];
    for (DPSetting *setting in section.systemSettings) {
        NSArray *change = remaining[setting.key];
        if (change != nil && ValuesEqual(change[1] == [NSNull null] ? nil : change[1], [setting storedValueInDomain:nil]))
            [remaining removeObjectForKey:setting.key];
    }
    [self refreshAll];
    if (success)
        [self say:NSLocalizedString(@"Applied.", nil) error:NO];
    else
        [self say:failure error:YES];
}

- (void)revert:(NSButton *)sender
{
    [_pending[[self sectionIdentifierOfButton:sender]] removeAllObjects];
    [self refreshAll];
    [self say:@"" error:NO];
}

#pragma mark Pane

- (NSView *)loadMainView
{
    _rows = [NSMutableArray array];
    _contentHeights = [NSMutableArray array];
    _sectionViews = [NSMutableArray array];
    _pending = [NSMutableDictionary dictionary];
    _applyButtons = [NSMutableDictionary dictionary];
    _revertButtons = [NSMutableDictionary dictionary];
    _selectedSection = -1;

    NSView *main = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, kPaneWidth, 400)];
    for (DPSection *section in [DPSection allSections]) {
        _pending[section.identifier] = [NSMutableDictionary dictionary];
        NSView *view = [self viewForSection:section];
        [_sectionViews addObject:view];
        [_contentHeights addObject:@([view frame].size.height)];
    }
    [self sizeClassicSection];

    // the list of sections on the left
    _sidebar = [[NSTableView alloc] initWithFrame:NSMakeRect(0, 0, kSidebarWidth, 200)];
    NSTableColumn *column = [[NSTableColumn alloc] initWithIdentifier:@"section"];
    [column setWidth:kSidebarWidth - 4];
    [column setEditable:NO];
    [column setDataCell:[[DPSidebarCell alloc] initTextCell:@""]];
    [_sidebar addTableColumn:column];
    [_sidebar setHeaderView:nil];
    [_sidebar setRowHeight:24];
    [_sidebar setAllowsEmptySelection:NO];
    [_sidebar setAllowsMultipleSelection:NO];
    [_sidebar setSelectionHighlightStyle:NSTableViewSelectionHighlightStyleSourceList];
    [_sidebar setDataSource:self];
    [_sidebar setDelegate:self];
    _sidebarScroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(10, kStatusHeight, kSidebarWidth, 360)];
    [_sidebarScroll setDocumentView:_sidebar];
    [_sidebarScroll setHasVerticalScroller:NO];
    [_sidebarScroll setBorderType:NSBezelBorder];
    [_sidebarScroll setAutoresizingMask:NSViewHeightSizable];
    [main addSubview:_sidebarScroll];

    // the selected section on the right
    _content = [[NSView alloc] initWithFrame:NSMakeRect(10 + kSidebarWidth + 10, kStatusHeight, kContentWidth, 360)];
    [_content setAutoresizingMask:NSViewHeightSizable];
    [main addSubview:_content];

    _status = MakeLabel(@"", NSMakeRect(kMargin, 6, kPaneWidth - 2 * kMargin, 18),
                        [NSFont systemFontOfSize:[NSFont smallSystemFontSize]], [NSColor grayColor], NSTextAlignmentLeft);
    [_status setAutoresizingMask:NSViewWidthSizable | NSViewMaxYMargin];
    [main addSubview:_status];

    [self setMainView:main];
    [self refreshAll];
    [self selectSectionAtIndex:0];
    [self mainViewDidLoad];
    return main;
}

- (void)willSelect
{
    // programs may have been started since the list was read
    [self listClassicPrograms];
    [self sizeClassicSection];
    [self refreshAll];
}

// Shows the section's view on the right.
- (void)selectSectionAtIndex:(NSInteger)index
{
    if (index < 0 || index >= (NSInteger)[_sectionViews count])
        return;
    if ([_sidebar selectedRow] != index) {
        [_sidebar selectRowIndexes:[NSIndexSet indexSetWithIndex:index] byExtendingSelection:NO];
        return;     // the selection change comes back here
    }
    if (_selectedSection == index)
        return;
    if (_selectedSection >= 0)
        [self removeSectionView];
    [self sectionLeft:_selectedSection];
    _selectedSection = index;
    [self say:@"" error:NO];
    [self sectionEntered:index];
    [self layoutSection];
}

// The host's convention (System Preferences): the main view is to be no taller than this.
- (void)setSystemPreferencesMaximumViewHeight:(CGFloat)height
{
    if (height == _maximumViewHeight)
        return;
    _maximumViewHeight = height;
    if (_selectedSection < 0)
        return;
    CGFloat offset = _sectionScroll != nil ? [[_sectionScroll contentView] bounds].origin.y : 0;
    [self removeSectionView];
    [self layoutSection];
    if (_sectionScroll != nil && offset > 0)
        [_sectionViews[_selectedSection] scrollPoint:NSMakePoint(0, offset)];
}

- (void)removeSectionView
{
    NSView *view = _sectionViews[_selectedSection];
    [view removeFromSuperview];
    [_sectionScroll removeFromSuperview];
    _sectionScroll = nil;
    [view setFrameSize:NSMakeSize(kContentWidth, [_contentHeights[_selectedSection] doubleValue])];
    for (NSButton *button in @[ _footerApply ?: (id)[NSNull null], _footerRevert ?: (id)[NSNull null] ]) {
        if ((id)button == [NSNull null])
            continue;
        [button setFrameOrigin:NSMakePoint([button frame].origin.x, _footerButtonY)];
        [view addSubview:button];
    }
    _footerApply = _footerRevert = nil;
}

// The pane is as tall as the section needs (but not shorter than the list, and not taller than
// the host has room for): the host follows when this changes. A section that does not fit
// scrolls; its Apply and Revert stay below the scrolled part.
- (void)layoutSection
{
    NSView *view = _sectionViews[_selectedSection];
    CGFloat contentHeight = [_contentHeights[_selectedSection] doubleValue];
    CGFloat listHeight = [_sidebar rowHeight] * [_sectionViews count] + 20;
    CGFloat height = MAX(contentHeight, listHeight);
    BOOL scrolls = NO;
    if (_maximumViewHeight > 0) {
        CGFloat room = MAX(_maximumViewHeight - kStatusHeight - 10, listHeight);
        scrolls = contentHeight > room;
        height = MIN(height, room);
    }
    NSView *main = [self mainView];
    if (fabs([main frame].size.height - (height + kStatusHeight + 10)) > 0.5)
        [main setFrameSize:NSMakeSize(kPaneWidth, height + kStatusHeight + 10)];
    [_sidebarScroll setFrame:NSMakeRect(10, kStatusHeight, kSidebarWidth, height)];
    [_content setFrame:NSMakeRect(10 + kSidebarWidth + 10, kStatusHeight, kContentWidth, height)];
    if (!scrolls) {
        // the section hangs from the top of the area, also when the host makes the pane taller
        [view setAutoresizingMask:NSViewMinYMargin];
        [view setFrame:NSMakeRect(0, height - contentHeight, kContentWidth, contentHeight)];
        [_content addSubview:view];
        [self linkKeyViews];
        return;
    }

    NSString *identifier = [[DPSection allSections][_selectedSection] identifier];
    _footerApply = _applyButtons[identifier];
    _footerRevert = _revertButtons[identifier];
    CGFloat footer = _footerApply != nil ? kFooterHeight : 0;
    if (_footerApply != nil) {
        _footerButtonY = [_footerApply frame].origin.y;
        for (NSButton *button in @[ _footerApply, _footerRevert ]) {
            [button setFrameOrigin:NSMakePoint([button frame].origin.x, 6)];
            [_content addSubview:button];
        }
    }

    _sectionScroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(0, footer, kContentWidth, height - footer)];
    [_sectionScroll setHasVerticalScroller:YES];
    [_sectionScroll setAutohidesScrollers:YES];
    [_sectionScroll setBorderType:NSNoBorder];
    [_sectionScroll setDrawsBackground:NO];
    CGFloat documentWidth = kContentWidth - [NSScroller scrollerWidth];
    [_sectionScroll setAutoresizingMask:NSViewHeightSizable];
    [view setAutoresizingMask:NSViewNotSizable];
    [view setFrame:NSMakeRect(0, 0, documentWidth, contentHeight - footer)];
    [_sectionScroll setDocumentView:view];
    [_content addSubview:_sectionScroll];
    [view scrollPoint:NSZeroPoint];
    [self linkKeyViews];
}

// A window does not take views that are added while it is shown into its key view loop, so Tab
// would not reach the controls of the section.
- (void)linkKeyViews
{
    if ([self isSelected])
        [[[self mainView] window] recalculateKeyViewLoop];
}

#pragma mark Sound

static BOOL IsSoundSection(NSInteger index)
{
    NSArray *sections = [DPSection allSections];
    return index >= 0 && index < (NSInteger)[sections count] && [[sections[index] identifier] isEqualToString:@"sound"];
}

// The Sound section listens to the devices while it is on show, and its tests stop when it is left.
- (void)sectionEntered:(NSInteger)index
{
    if (IsSoundSection(index) && [self isSelected])
        [_sound activate];
}

- (void)sectionLeft:(NSInteger)index
{
    if (IsSoundSection(index))
        [_sound deactivate];
}

- (void)didSelect
{
    [super didSelect];
    [self sectionEntered:_selectedSection];
    [[[self mainView] window] recalculateKeyViewLoop];
    _observedWindow = [[self mainView] window];
    [_observedWindow addObserver:self forKeyPath:@"firstResponder" options:0 context:NULL];
}

- (void)willUnselect
{
    [_observedWindow removeObserver:self forKeyPath:@"firstResponder"];
    _observedWindow = nil;
    [self sectionLeft:_selectedSection];
}

// AppKit does not scroll to the control the focus moves to (with Tab), so the pane does.
- (void)observeValueForKeyPath:(NSString *)keyPath ofObject:(id)object change:(NSDictionary *)change context:(void *)context
{
    if (object != _observedWindow) {
        [super observeValueForKeyPath:keyPath ofObject:object change:change context:context];
        return;
    }
    id responder = [_observedWindow firstResponder];
    // a text field is edited through the window's field editor, whose delegate is the field
    if ([responder isKindOfClass:[NSText class]] && [responder isFieldEditor])
        responder = [responder delegate];
    if (_sectionScroll != nil && [responder isKindOfClass:[NSView class]] && [responder isDescendantOf:_sectionViews[_selectedSection]])
        [responder scrollRectToVisible:[responder bounds]];
}

#pragma mark Section list

- (NSInteger)numberOfRowsInTableView:(NSTableView *)tableView
{
    return (NSInteger)[[DPSection allSections] count];
}

- (id)tableView:(NSTableView *)tableView objectValueForTableColumn:(NSTableColumn *)column row:(NSInteger)row
{
    return [[DPSection allSections][row] title];
}

- (void)tableView:(NSTableView *)tableView willDisplayCell:(id)cell forTableColumn:(NSTableColumn *)column row:(NSInteger)row
{
    [cell setImage:IconForSection([[DPSection allSections][row] identifier])];
}

- (BOOL)tableView:(NSTableView *)tableView shouldEditTableColumn:(NSTableColumn *)column row:(NSInteger)row
{
    return NO;
}

- (void)tableViewSelectionDidChange:(NSNotification *)notification
{
    [self selectSectionAtIndex:[_sidebar selectedRow]];
}

#pragma mark Anchors

// An anchor names a section (as its identifier or title) or the key of a setting in it.
- (void)handleSystemPreferencesAnchor:(NSString *)anchor
{
    NSString *wanted = [[anchor stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]] lowercaseString];
    if ([wanted length] == 0 || _sidebar == nil)
        return;
    NSMutableDictionary *aliases = [NSMutableDictionary dictionary];
    aliases[@"application lifecycle"] = @"applications";
    aliases[@"keyboard and input"] = @"keyboard";
    aliases[@"display and windows"] = @"display";
    aliases[@"file dialogs"] = @"files";
    aliases[@"platform identity"] = @"identity";
    aliases[@"metal diagnostics"] = @"metal";
    aliases[@"classic programs"] = @"classic";
    NSString *target = aliases[wanted];
    for (DPSection *section in [DPSection allSections]) {
        if ([[section.identifier lowercaseString] isEqualToString:wanted] || [[section.title lowercaseString] isEqualToString:wanted])
            target = section.identifier;
        for (DPSetting *setting in [section.userSettings arrayByAddingObjectsFromArray:section.systemSettings ?: @[]]) {
            if (target == nil && [[setting.key lowercaseString] isEqualToString:wanted])
                target = section.identifier;
        }
    }
    if (target == nil)
        return;
    NSArray *sections = [DPSection allSections];
    for (NSUInteger i = 0; i < [sections count]; i++)
        if ([[sections[i] identifier] isEqualToString:target])
            [self selectSectionAtIndex:(NSInteger)i];
}

@end
