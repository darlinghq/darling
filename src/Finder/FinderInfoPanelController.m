/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

#import "FinderInfoPanelController.h"
#import "FinderContextMenu.h"
#import "FinderInfoResourceDecoder.h"
#import "FinderItemActions.h"
#import "FinderOperationQueue.h"
#import "FinderPathname.h"
#import <CoreServices/CoreServices.h>
#include <grp.h>
#include <math.h>
#include <pwd.h>
#include <stdatomic.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

static NSString *const FinderCommentAttribute = @"com.apple.metadata:kMDItemFinderComment";
static NSString *const FinderInfoAttribute = @"com.apple.FinderInfo";
static const uint16_t FinderInfoIsStationery = 0x0800;

static NSTextField *FinderInfoText(NSString *text, NSRect frame, NSTextAlignment alignment)
{
    NSTextField *field = [[NSTextField alloc] initWithFrame:frame];
    field.stringValue = text;
    field.editable = NO;
    field.selectable = NO;
    field.bordered = NO;
    field.drawsBackground = NO;
    field.alignment = alignment;
    field.font = [NSFont systemFontOfSize:[NSFont smallSystemFontSize]];
    field.lineBreakMode = NSLineBreakByTruncatingMiddle;
    return field;
}

@interface FinderInfoValueField : NSTextField {
    NSAttributedString *_displayPath;
}
- (CGFloat)setPath:(NSString *)path;
@end

@implementation FinderInfoValueField

- (NSMenu *)menuForEvent:(NSEvent *)event
{
    NSMenu *menu = [[NSMenu alloc] initWithTitle:@""];
    [menu addItemWithTitle:@"Copy" action:@selector(copyValue:) keyEquivalent:@""].target = self;
    return menu;
}

- (void)copyValue:(id)sender
{
    NSText *editor = [self currentEditor];
    if (editor != nil && editor.selectedRange.length > 0) {
        [editor copy:sender];
        return;
    }
    NSPasteboard *pasteboard = [NSPasteboard generalPasteboard];
    [pasteboard clearContents];
    [pasteboard writeObjects:@[ self.stringValue ]];
}

static CGFloat FinderInfoPathHeight(NSString *text, CGFloat width, NSDictionary *attributes)
{
    return ceil(NSHeight([text boundingRectWithSize:NSMakeSize(width, CGFLOAT_MAX)
                                           options:NSStringDrawingUsesLineFragmentOrigin
                                        attributes:attributes]));
}

// The field editor keeps the full value, even when the resting field shows an ellipsis.
- (CGFloat)setPath:(NSString *)path
{
    self.stringValue = path;
    [[self cell] setScrollable:NO];
    self.lineBreakMode = NSLineBreakByCharWrapping;

    NSMutableParagraphStyle *style = [[NSMutableParagraphStyle alloc] init];
    style.lineBreakMode = NSLineBreakByCharWrapping;
    NSDictionary *attributes = @{ NSFontAttributeName: self.font, NSParagraphStyleAttributeName: style,
                                  NSForegroundColorAttributeName: [NSColor controlTextColor] };
    CGFloat width = NSWidth([self.cell drawingRectForBounds:self.bounds]);
    CGFloat limit = FinderInfoPathHeight(@"X\nX\nX\nX", width, attributes);
    CGFloat height = FinderInfoPathHeight(path, width, attributes);
    NSString *display = path;
    if (height > limit) {
        NSUInteger low = 0, high = path.length - 1;
        display = @"…";
        while (low <= high) {
            NSUInteger kept = low + (high - low) / 2;
            NSUInteger left = (kept + 1) / 2, right = path.length - kept / 2;
            if (left > 0)
                left = [path rangeOfComposedCharacterSequenceAtIndex:left].location;
            if (right < path.length) {
                NSRange boundary = [path rangeOfComposedCharacterSequenceAtIndex:right];
                if (boundary.location != right)
                    right = NSMaxRange(boundary);
            }
            NSString *candidate = [NSString stringWithFormat:@"%@…%@", [path substringToIndex:left],
                                                                      [path substringFromIndex:right]];
            if (FinderInfoPathHeight(candidate, width, attributes) <= limit) {
                display = candidate;
                low = kept + 1;
            } else {
                if (kept == 0)
                    break;
                high = kept - 1;
            }
        }
        height = limit;
    }
    _displayPath = [[NSAttributedString alloc] initWithString:display attributes:attributes];
    return MAX(16, height + 2);
}

- (void)drawRect:(NSRect)dirtyRect
{
    if (_displayPath == nil)
        [super drawRect:dirtyRect];
    else if ([self currentEditor] == nil)
        [_displayPath drawWithRect:[self.cell drawingRectForBounds:self.bounds] options:NSStringDrawingUsesLineFragmentOrigin];
}

@end

@interface FinderInfoIconView : NSImageView
@property (nonatomic) NSURL *item;
@end

@implementation FinderInfoIconView

- (NSMenu *)menuForEvent:(NSEvent *)event
{
    if (self.item == nil)
        return nil;
    NSMenu *menu = [[NSMenu alloc] initWithTitle:@""];
    [FinderContextMenu addCopyPathnameToMenu:menu forItems:@[ self.item ]];
    return menu;
}

@end

static NSString *FinderInfoDate(NSDate *date)
{
    if (date == nil)
        return @"--";
    NSDateFormatter *formatter = [[NSDateFormatter alloc] init];
    formatter.dateStyle = NSDateFormatterMediumStyle;
    formatter.timeStyle = NSDateFormatterShortStyle;
    return [formatter stringFromDate:date];
}

static NSString *FinderInfoBytes(int64_t bytes)
{
    return [NSByteCountFormatter stringFromByteCount:bytes countStyle:NSByteCountFormatterCountStyleFile];
}

static NSString *FinderInfoGrouped(int64_t number)
{
    NSNumberFormatter *grouping = [[NSNumberFormatter alloc] init];
    grouping.numberStyle = NSNumberFormatterDecimalStyle;
    return [grouping stringFromNumber:@(number)];
}

// "4 KB on disk (1,234 bytes)"
static NSString *FinderInfoSize(int64_t onDisk, int64_t bytes)
{
    return [NSString stringWithFormat:@"%@ on disk (%@ bytes)", FinderInfoBytes(onDisk), FinderInfoGrouped(bytes)];
}

// Open panels by the standardized path of their item
static NSMutableDictionary<NSString *, FinderInfoPanelController *> *FinderInfoPanels(void)
{
    static NSMutableDictionary *panels;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        panels = [NSMutableDictionary dictionary];
    });
    return panels;
}

static NSString *FinderInfoKey(NSURL *item)
{
    return [[[item URLByStandardizingPath] path] stringByStandardizingPath];
}

// The file type or creator code in the Finder info (bytes of offset to offset + 4), nil if it is empty
static NSString *FinderInfoCode(NSData *finderInfo, NSUInteger offset)
{
    if ([finderInfo length] < offset + 4)
        return nil;
    const uint8_t *bytes = [finderInfo bytes] + offset;
    if (bytes[0] == 0 && bytes[1] == 0 && bytes[2] == 0 && bytes[3] == 0)
        return nil;
    return [[NSString alloc] initWithBytes:bytes length:4 encoding:NSMacOSRomanStringEncoding];
}

static NSData *FinderInfoReadAttribute(NSURL *item, NSString *name)
{
    const char *path = [item fileSystemRepresentation];
    ssize_t size = getxattr(path, [name UTF8String], NULL, 0, 0, XATTR_NOFOLLOW);
    if (size <= 0)
        return nil;
    NSMutableData *data = [NSMutableData dataWithLength:size];
    ssize_t read = getxattr(path, [name UTF8String], [data mutableBytes], size, 0, XATTR_NOFOLLOW);
    if (read < 0)
        return nil;
    [data setLength:read];
    return data;
}

static NSString *FinderInfoReadComment(NSURL *item)
{
    NSData *data = FinderInfoReadAttribute(item, FinderCommentAttribute);
    if (data == nil)
        return nil;
    id value = [NSPropertyListSerialization propertyListWithData:data options:NSPropertyListImmutable format:NULL error:NULL];
    return [value isKindOfClass:[NSString class]] ? value : nil;
}

static NSData *FinderInfoCopyResource(ResType type, ResID resourceID)
{
    Handle resource = Get1Resource(type, resourceID);
    if (resource == NULL)
        return nil;
    long length = GetHandleSize(resource);
    NSData *data = nil;
    if (length >= 0) {
        HLock(resource);
        if (*resource != NULL || length == 0)
            data = [NSData dataWithBytes:*resource length:(NSUInteger) length];
        HUnlock(resource);
    }
    ReleaseResource(resource);
    return data;
}

// Copies only the resources used by Get Info, then closes the resource fork and puts the previous resource file back.
static NSDictionary<NSString *, NSData *> *FinderInfoReadResources(NSURL *item)
{
    FSRef ref;
    Boolean isDirectory = false;
    if (FSPathMakeRef((const UInt8 *) [item fileSystemRepresentation], &ref, &isDirectory) != noErr || isDirectory)
        return @{};
    HFSUniStr255 forkName;
    if (FSGetResourceForkName(&forkName) != noErr)
        return @{};

    ResFileRefNum previous = CurResFile(), file = kResFileNotOpened;
    if (FSOpenResourceFile(&ref, forkName.length, forkName.unicode, fsRdPerm, &file) != noErr)
        return @{};
    NSMutableDictionary<NSString *, NSData *> *resources = [NSMutableDictionary dictionary];
    @try {
        UseResFile(file);
        NSArray<NSString *> *keys = @[ @"version", @"product", @"sizeDeveloper", @"sizePreferred", @"sizeMinimum" ];
        const ResType types[] = { 'vers', 'vers', 'SIZE', 'SIZE', 'SIZE' };
        const ResID resourceIDs[] = { 1, 2, -1, 0, 1 };
        for (NSUInteger i = 0; i < [keys count]; i++) {
            NSData *data = FinderInfoCopyResource(types[i], resourceIDs[i]);
            if (data != nil)
                resources[keys[i]] = data;
        }
    } @finally {
        CloseResFile(file);
        if (previous != kResFileNotOpened)
            UseResFile(previous);
    }
    return resources;
}

static NSString *FinderInfoResourceString(const uint8_t *bytes, size_t length)
{
    if (length == 0)
        return nil;
    // The vers region identifies its intended script system. Get Info uses MacRoman for all classic strings here;
    // unsupported region codes are retained by the decoder but do not change that decoding.
    NSString *text = [[NSString alloc] initWithBytes:bytes length:length encoding:NSMacOSRomanStringEncoding];
    text = [text stringByReplacingOccurrencesOfString:@"\r\n" withString:@"\n"];
    return [text stringByReplacingOccurrencesOfString:@"\r" withString:@"\n"];
}

static NSString *FinderInfoVersionString(NSData *data, BOOL product)
{
    FinderInfoVersionResource version;
    if (data == nil || !FinderInfoDecodeVersionResource([data bytes], [data length], &version))
        return nil;
    if (version.longVersionLength != 0)
        return FinderInfoResourceString(version.longVersion, version.longVersionLength);
    if (product)
        return nil;
    if (version.shortVersionLength != 0)
        return FinderInfoResourceString(version.shortVersion, version.shortVersionLength);
    char number[32];
    return FinderInfoFormatVersionNumber(&version, number, sizeof(number)) ? [NSString stringWithUTF8String:number] : nil;
}

static NSString *FinderInfoBundleString(NSBundle *bundle, NSString *key)
{
    id value = [bundle objectForInfoDictionaryKey:key];
    return [value isKindOfClass:[NSString class]] && [value length] != 0 ? value : nil;
}

static NSString *FinderInfoMemorySize(uint32_t bytes)
{
    return [NSString stringWithFormat:@"%u K", bytes / 1024];
}

static NSDictionary<NSString *, NSString *> *FinderInfoAdditionalValues(NSURL *item, BOOL isDirectory, BOOL isRegular,
                                                                         NSData *finderInfo, NSString *type)
{
    NSMutableDictionary<NSString *, NSString *> *values = [NSMutableDictionary dictionary];
    if (isDirectory) {
        NSBundle *bundle = [NSBundle bundleWithURL:item];
        NSString *version = FinderInfoBundleString(bundle, @"CFBundleShortVersionString");
        if (version == nil)
            version = FinderInfoBundleString(bundle, @"CFBundleVersion");
        if (version != nil)
            values[@"version"] = version;
        NSString *copyright = FinderInfoBundleString(bundle, @"NSHumanReadableCopyright");
        if (copyright != nil)
            values[@"copyright"] = copyright;
    } else if (isRegular) {
        NSDictionary<NSString *, NSData *> *resources = FinderInfoReadResources(item);
        NSString *version = FinderInfoVersionString(resources[@"version"], NO);
        NSString *product = FinderInfoVersionString(resources[@"product"], YES);
        if (version != nil)
            values[@"version"] = version;
        if (product != nil)
            values[@"product"] = product;

        if ([type isEqual:@"APPL"]) {
            FinderInfoSizeResource developer = { 0 }, preferred = { 0 }, minimum = { 0 };
            BOOL hasDeveloper = FinderInfoDecodeSizeResource([resources[@"sizeDeveloper"] bytes],
                                                               [resources[@"sizeDeveloper"] length], &developer);
            BOOL hasPreferred = FinderInfoDecodeSizeResource([resources[@"sizePreferred"] bytes],
                                                               [resources[@"sizePreferred"] length], &preferred);
            BOOL hasMinimum = FinderInfoDecodeSizeResource([resources[@"sizeMinimum"] bytes],
                                                             [resources[@"sizeMinimum"] length], &minimum);
            if (hasDeveloper)
                values[@"memorySuggested"] = FinderInfoMemorySize(developer.preferredSize);
            if (hasMinimum || hasDeveloper)
                values[@"memoryMinimum"] = FinderInfoMemorySize(hasMinimum ? minimum.minimumSize : developer.minimumSize);
            if (hasPreferred || hasDeveloper)
                values[@"memoryPreferred"] = FinderInfoMemorySize(hasPreferred ? preferred.preferredSize : developer.preferredSize);
        }
    }

    if (isRegular && [finderInfo length] >= 10) {
        const uint8_t *bytes = [finderInfo bytes];
        uint16_t flags = ((uint16_t) bytes[8] << 8) | bytes[9];
        if ((flags & FinderInfoIsStationery) != 0)
            values[@"stationery"] = @"Yes";
    }
    return values;
}

static BOOL FinderInfoWriteComment(NSURL *item, NSString *comment)
{
    const char *path = [item fileSystemRepresentation];
    if ([comment length] == 0)
        return removexattr(path, [FinderCommentAttribute UTF8String], XATTR_NOFOLLOW) == 0 || errno == ENOATTR;
    NSData *data = [NSPropertyListSerialization dataWithPropertyList:comment
                                                              format:NSPropertyListBinaryFormat_v1_0
                                                             options:0
                                                               error:NULL];
    return data != nil && setxattr(path, [FinderCommentAttribute UTF8String], [data bytes], [data length], 0, XATTR_NOFOLLOW) == 0;
}

static NSString *FinderInfoUserName(uid_t uid)
{
    struct passwd *entry = getpwuid(uid);
    return entry != NULL ? [NSString stringWithUTF8String:entry->pw_name] : [NSString stringWithFormat:@"%u", uid];
}

static NSString *FinderInfoGroupName(gid_t gid)
{
    struct group *entry = getgrgid(gid);
    return entry != NULL ? [NSString stringWithUTF8String:entry->gr_name] : [NSString stringWithFormat:@"%u", gid];
}

// An id given by name or by number
static BOOL FinderInfoParseID(NSString *text, BOOL user, uint32_t *id)
{
    NSString *trimmed = [text stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
    if ([trimmed length] == 0)
        return NO;
    if (user) {
        struct passwd *entry = getpwnam([trimmed UTF8String]);
        if (entry != NULL) {
            *id = entry->pw_uid;
            return YES;
        }
    } else {
        struct group *entry = getgrnam([trimmed UTF8String]);
        if (entry != NULL) {
            *id = entry->gr_gid;
            return YES;
        }
    }
    NSScanner *scanner = [NSScanner scannerWithString:trimmed];
    long long number = 0;
    if ([scanner scanLongLong:&number] && [scanner isAtEnd] && number >= 0 && number <= UINT32_MAX) {
        *id = (uint32_t) number;
        return YES;
    }
    return NO;
}

// Set when the panel closes, so a count still running stops
@interface FinderInfoCancellation : NSObject {
@public
    atomic_bool cancelled;
}
@end

@implementation FinderInfoCancellation
@end

@interface FinderInfoPanelController () <NSWindowDelegate>
@end

// The same application, whichever way Launch Services spelled its location
static BOOL FinderSameApplication(NSURL *a, NSURL *b)
{
    return a != nil && b != nil && [[[a URLByStandardizingPath] path] isEqual:[[b URLByStandardizingPath] path]];
}

@implementation FinderInfoPanelController {
    NSMutableDictionary<NSString *, NSTextField *> *_values;
    FinderInfoCancellation *_cancellation;
    NSString *_key;
    FinderInfoIconView *_icon;
    NSTextField *_nameField, *_commentsField, *_ownerField, *_groupField;
    NSButton *_lockedButton, *_changeAllButton;
    NSArray<NSButton *> *_permissionButtons;
    NSPopUpButton *_openWithPopUp;
    NSURL *_defaultApplication;
    BOOL _isFolder;
}

+ (FinderInfoPanelController *)showInfoForItem:(NSURL *)item
{
    NSString *key = FinderInfoKey(item);
    FinderInfoPanelController *controller = FinderInfoPanels()[key];
    if (controller == nil) {
        controller = [[FinderInfoPanelController alloc] initWithItem:item key:key];
        FinderInfoPanels()[key] = controller;
    }
    [controller showWindow:nil];
    return controller;
}

- (NSTextField *)nameField { return _nameField; }
- (NSTextField *)commentsField { return _commentsField; }
- (NSTextField *)ownerField { return _ownerField; }
- (NSTextField *)groupField { return _groupField; }
- (NSButton *)lockedButton { return _lockedButton; }
- (NSArray<NSButton *> *)permissionButtons { return _permissionButtons; }
- (NSPopUpButton *)openWithPopUp { return _openWithPopUp; }
- (NSButton *)changeAllButton { return _changeAllButton; }

// A row of the panel: a label on the left, and a value
- (NSTextField *)addRow:(NSString *)row label:(NSString *)label at:(CGFloat *)y in:(NSView *)content
{
    const CGFloat margin = 16, labelWidth = 92, rowHeight = 20;
    NSRect bounds = content.bounds;
    *y -= rowHeight;
    [content addSubview:FinderInfoText(label, NSMakeRect(margin, *y, labelWidth, rowHeight - 4), NSTextAlignmentRight)];
    NSTextField *value = FinderInfoText(@"", NSMakeRect(margin + labelWidth + 6, *y, NSWidth(bounds) - labelWidth - margin * 2 - 6, rowHeight - 4),
                                        NSTextAlignmentLeft);
    [content addSubview:value];
    _values[row] = value;
    return value;
}

- (void)addSelectableRow:(NSString *)row label:(NSString *)label path:(NSString *)path at:(CGFloat *)y in:(NSView *)content
{
    const CGFloat margin = 16, labelWidth = 92;
    CGFloat x = margin + labelWidth + 6;
    CGFloat width = NSWidth(content.bounds) - x - margin;
    FinderInfoValueField *value = [[FinderInfoValueField alloc] initWithFrame:NSMakeRect(x, 0, width, 16)];
    value.font = [NSFont systemFontOfSize:[NSFont smallSystemFontSize]];
    value.bezeled = NO;
    value.bordered = NO;
    value.drawsBackground = NO;
    value.editable = NO;
    value.selectable = YES;
    value.lineBreakMode = NSLineBreakByTruncatingMiddle;

    CGFloat height = path == nil ? 16 : [value setPath:path];
    [content addSubview:FinderInfoText(label, NSMakeRect(margin, *y - 20, labelWidth, 16), NSTextAlignmentRight)];
    *y -= height + 4;
    value.frame = NSMakeRect(x, *y, width, height);
    if (path != nil)
        value.toolTip = path;
    [content addSubview:value];
    _values[row] = value;
}

// A resource or bundle string may contain line breaks or need wrapping; show up to six lines and give them room.
- (NSTextField *)addTextRow:(NSString *)row label:(NSString *)label value:(NSString *)text at:(CGFloat *)y in:(NSView *)content
{
    const CGFloat margin = 16, labelWidth = 92;
    CGFloat valueWidth = NSWidth(content.bounds) - labelWidth - margin * 2 - 6;
    NSFont *font = [NSFont systemFontOfSize:[NSFont smallSystemFontSize]];
    CGFloat lineHeight = ceil([font ascender] - [font descender] + [font leading]);
    if (lineHeight < 1)
        lineHeight = 16;
    NSRect measured = [text boundingRectWithSize:NSMakeSize(valueWidth, CGFLOAT_MAX)
                                         options:NSStringDrawingUsesLineFragmentOrigin
                                      attributes:@{ NSFontAttributeName: font }];
    NSUInteger lines = (NSUInteger) ceil(NSHeight(measured) / lineHeight);
    NSUInteger explicitLines = [[text componentsSeparatedByString:@"\n"] count];
    if (lines < explicitLines)
        lines = explicitLines;
    if (lines < 1)
        lines = 1;
    if (lines > 6)
        lines = 6;
    CGFloat rowHeight = MAX(20, lines * lineHeight + 4);
    *y -= rowHeight;
    [content addSubview:FinderInfoText(label, NSMakeRect(margin, *y + rowHeight - 20, labelWidth, 16), NSTextAlignmentRight)];
    NSTextField *value = FinderInfoText(text, NSMakeRect(margin + labelWidth + 6, *y, valueWidth, rowHeight - 4), NSTextAlignmentLeft);
    value.lineBreakMode = NSLineBreakByWordWrapping;
    [[value cell] setWraps:YES];
    [[value cell] setScrollable:NO];
    [content addSubview:value];
    _values[row] = value;
    return value;
}

- (NSTextField *)addEditableRow:(NSString *)row label:(NSString *)label at:(CGFloat *)y in:(NSView *)content action:(SEL)action
{
    NSTextField *field = [self addRow:row label:label at:y in:content];
    field.editable = YES;
    field.selectable = YES;
    field.bezeled = YES;
    field.bezelStyle = NSTextFieldSquareBezel;
    field.drawsBackground = YES;
    field.backgroundColor = [NSColor textBackgroundColor];
    field.frame = NSMakeRect(NSMinX(field.frame), NSMinY(field.frame) - 2, NSWidth(field.frame), 20);
    field.target = self;
    field.action = action;
    return field;
}

- (instancetype)initWithItem:(NSURL *)item key:(NSString *)key
{
    const CGFloat width = 360, margin = 16;
    NSPanel *panel = [[NSPanel alloc] initWithContentRect:NSMakeRect(0, 0, width, 700)
                                                styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                                  backing:NSBackingStoreBuffered
                                                    defer:NO];
    if ((self = [super initWithWindow:panel])) {
        _item = item;
        _key = key;
        _values = [NSMutableDictionary dictionary];
        panel.releasedWhenClosed = NO;
        panel.hidesOnDeactivate = NO;
        panel.delegate = self;

        struct stat st;
        BOOL exists = lstat([item fileSystemRepresentation], &st) == 0;
        _isFolder = exists && S_ISDIR(st.st_mode) && ![[NSWorkspace sharedWorkspace] isFilePackageAtPath:[item path]];
        BOOL isRegular = exists && S_ISREG(st.st_mode);
        NSData *finderInfo = isRegular ? FinderInfoReadAttribute(item, FinderInfoAttribute) : nil;
        NSString *type = FinderInfoCode(finderInfo, 0), *creator = FinderInfoCode(finderInfo, 4);
        NSDictionary<NSString *, NSString *> *additional = FinderInfoAdditionalValues(item, exists && S_ISDIR(st.st_mode), isRegular, finderInfo, type);

        NSView *content = panel.contentView;
        // Laid out from the top of a tall content view, which is then cut to what it holds
        CGFloat y = NSHeight(content.bounds) - margin;

        _icon = [[FinderInfoIconView alloc] initWithFrame:NSMakeRect(margin, y - 32, 32, 32)];
        _icon.imageScaling = NSImageScaleProportionallyUpOrDown;
        [content addSubview:_icon];
        _nameField = [[NSTextField alloc] initWithFrame:NSMakeRect(margin + 40, y - 26, width - margin * 2 - 40, 22)];
        _nameField.bezelStyle = NSTextFieldSquareBezel;
        _nameField.bezeled = YES;
        _nameField.target = self;
        _nameField.action = @selector(nameCommitted:);
        [content addSubview:_nameField];
        _values[@"name"] = _nameField;
        y -= 40;

        NSString *where = [FinderPathname(item) isEqual:@"/"] ? @"/" : FinderPathname([item URLByDeletingLastPathComponent]);
        [self addSelectableRow:@"kind" label:@"Kind:" path:nil at:&y in:content];
        [self addSelectableRow:@"size" label:@"Size:" path:nil at:&y in:content];
        [self addSelectableRow:@"where" label:@"Where:" path:where at:&y in:content];
        [self addSelectableRow:@"created" label:@"Created:" path:nil at:&y in:content];
        [self addSelectableRow:@"modified" label:@"Modified:" path:nil at:&y in:content];
        [self addSelectableRow:@"opened" label:@"Last opened:" path:nil at:&y in:content];

        for (NSArray<NSString *> *entry in @[
            @[ @"version", @"Version:" ], @[ @"product", @"Product:" ], @[ @"copyright", @"Copyright:" ],
        ]) {
            NSString *value = additional[entry[0]];
            if (value != nil)
                [self addTextRow:entry[0] label:entry[1] value:value at:&y in:content];
        }
        for (NSArray<NSString *> *entry in @[
            @[ @"memorySuggested", @"Suggested size:" ], @[ @"memoryMinimum", @"Minimum size:" ],
            @[ @"memoryPreferred", @"Preferred size:" ], @[ @"stationery", @"Stationery pad:" ],
        ]) {
            NSString *value = additional[entry[0]];
            if (value != nil) {
                [self addRow:entry[0] label:entry[1] at:&y in:content];
                [self setValue:value forRow:entry[0]];
            }
        }
        if (type != nil) {
            [self addRow:@"type" label:@"File type:" at:&y in:content];
            [self setValue:type forRow:@"type"];
        }
        if (creator != nil) {
            [self addRow:@"creator" label:@"Creator:" at:&y in:content];
            [self setValue:creator forRow:@"creator"];
        }
        y -= 6;

        if (!_isFolder)
            [self addOpenWithAt:&y in:content];
        _commentsField = [self addEditableRow:@"comments" label:@"Comments:" at:&y in:content action:@selector(commentCommitted:)];
        y -= 6;

        // Offered where the file system takes the flag: setting the flags an item has already shows whether it does
        if (exists && (S_ISREG(st.st_mode) || S_ISDIR(st.st_mode)) && chflags([item fileSystemRepresentation], st.st_flags) == 0) {
            y -= 22;
            _lockedButton = [NSButton checkboxWithTitle:@"Locked" target:self action:@selector(lockedChanged:)];
            _lockedButton.frame = NSMakeRect(margin + 98, y, 200, 18);
            [content addSubview:_lockedButton];
        }

        _ownerField = [self addEditableRow:@"owner" label:@"Owner:" at:&y in:content action:@selector(ownerCommitted:)];
        _groupField = [self addEditableRow:@"group" label:@"Group:" at:&y in:content action:@selector(groupCommitted:)];
        [self addPermissionsAt:&y in:content];

        CGFloat height = NSHeight(content.bounds) - y + margin;
        // Everything was placed from the top: moving the origin down by the cut keeps it where it is
        CGFloat cut = NSHeight(content.bounds) - height;
        [panel setContentSize:NSMakeSize(width, height)];
        for (NSView *view in content.subviews)
            [view setFrameOrigin:NSMakePoint(NSMinX(view.frame), NSMinY(view.frame) - cut)];

        [self fillValues];
        [panel recalculateKeyViewLoop];
        panel.initialFirstResponder = content;
        [panel center];
    }
    return self;
}

- (void)addOpenWithAt:(CGFloat *)y in:(NSView *)content
{
    const CGFloat margin = 16, labelWidth = 92;
    *y -= 26;
    [content addSubview:FinderInfoText(@"Open with:", NSMakeRect(margin, *y + 4, labelWidth, 16), NSTextAlignmentRight)];
    _openWithPopUp = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(margin + labelWidth + 6, *y, NSWidth(content.bounds) - margin * 2 - labelWidth - 6, 24) pullsDown:NO];
    [content addSubview:_openWithPopUp];
    *y -= 32;
    _changeAllButton = [[NSButton alloc] initWithFrame:NSMakeRect(margin + labelWidth + 6, *y, 130, 32)];
    _changeAllButton.title = @"Change All…";
    _changeAllButton.bezelStyle = NSBezelStyleRounded;
    _changeAllButton.target = self;
    _changeAllButton.action = @selector(changeAll:);
    [content addSubview:_changeAllButton];

    NSURL *preferred = nil;
    NSArray<NSURL *> *applications = [FinderContextMenu applicationsForItem:_item defaultApplication:&preferred];
    _defaultApplication = preferred;
    for (NSURL *application in applications) {
        NSString *title = [FinderContextMenu nameForApplication:application];
        if (FinderSameApplication(application, _defaultApplication))
            title = [title stringByAppendingString:@" (default)"];
        [_openWithPopUp addItemWithTitle:title];
        NSMenuItem *entry = [_openWithPopUp lastItem];
        entry.representedObject = application;
        NSImage *icon = [[[NSWorkspace sharedWorkspace] iconForFile:[application path]] copy];
        [icon setSize:NSMakeSize(16, 16)];
        entry.image = icon;
        if (FinderSameApplication(application, _defaultApplication))
            [_openWithPopUp selectItem:entry];
    }
    if ([applications count] == 0) {
        [_openWithPopUp addItemWithTitle:@"None"];
        _openWithPopUp.enabled = NO;
    }
    _openWithPopUp.target = self;
    _openWithPopUp.action = @selector(openWithChosen:);
    _changeAllButton.enabled = NO;
}

- (void)addPermissionsAt:(CGFloat *)y in:(NSView *)content
{
    const CGFloat margin = 16, labelWidth = 92, column = 56, rowTitle = 54;
    *y -= 22;
    NSArray<NSString *> *columns = @[ @"Read", @"Write", @"Execute" ];
    for (NSUInteger c = 0; c < 3; c++)
        [content addSubview:FinderInfoText(columns[c], NSMakeRect(margin + labelWidth + 6 + rowTitle + c * column, *y, column, 16), NSTextAlignmentLeft)];
    NSMutableArray<NSButton *> *buttons = [NSMutableArray array];
    NSArray<NSString *> *rows = @[ @"Owner", @"Group", @"Others" ];
    for (NSUInteger r = 0; r < 3; r++) {
        *y -= 20;
        [content addSubview:FinderInfoText(r == 0 ? @"Permissions:" : @"", NSMakeRect(margin, *y, labelWidth, 16), NSTextAlignmentRight)];
        [content addSubview:FinderInfoText(rows[r], NSMakeRect(margin + labelWidth + 6, *y, rowTitle - 4, 16), NSTextAlignmentLeft)];
        for (NSUInteger c = 0; c < 3; c++) {
            NSButton *box = [NSButton checkboxWithTitle:@"" target:self action:@selector(permissionChanged:)];
            box.frame = NSMakeRect(margin + labelWidth + 6 + rowTitle + c * column, *y, 24, 18);
            box.tag = (NSInteger) (r * 3 + c);
            [content addSubview:box];
            [buttons addObject:box];
        }
    }
    _permissionButtons = buttons;
}

- (void)fillValues
{
    NSDictionary<NSURLResourceKey, id> *values = [_item resourceValuesForKeys:@[
        NSURLLocalizedTypeDescriptionKey, NSURLIsDirectoryKey, NSURLIsPackageKey, NSURLFileSizeKey,
        NSURLCreationDateKey, NSURLContentModificationDateKey, NSURLContentAccessDateKey
    ] error:NULL];
    NSString *name = [[NSFileManager defaultManager] displayNameAtPath:[_item path]];
    self.window.title = [NSString stringWithFormat:@"%@ Info", name];
    _icon.item = _item;
    _icon.image = [[NSWorkspace sharedWorkspace] iconForFile:[_item path]];
    [self setValue:[_item lastPathComponent] forRow:@"name"];
    [self setValue:values[NSURLLocalizedTypeDescriptionKey] ?: @"--" forRow:@"kind"];
    [self setValue:FinderInfoDate(values[NSURLCreationDateKey]) forRow:@"created"];
    [self setValue:FinderInfoDate(values[NSURLContentModificationDateKey]) forRow:@"modified"];
    [self setValue:FinderInfoDate(values[NSURLContentAccessDateKey]) forRow:@"opened"];
    [self setValue:FinderInfoReadComment(_item) ?: @"" forRow:@"comments"];
    [self refreshAttributes];

    if ([values[NSURLIsDirectoryKey] boolValue]) {
        [self setValue:@"Calculating…" forRow:@"size"];
        [self countFolder];
    } else {
        struct stat st;
        int64_t bytes = [values[NSURLFileSizeKey] longLongValue];
        int64_t onDisk = lstat([_item fileSystemRepresentation], &st) == 0 ? (int64_t) st.st_blocks * 512 : bytes;
        [self setValue:FinderInfoSize(onDisk, bytes) forRow:@"size"];
    }
}

- (void)refreshAttributes
{
    struct stat st;
    if (lstat([_item fileSystemRepresentation], &st) != 0)
        return;
    [self setValue:FinderInfoUserName(st.st_uid) forRow:@"owner"];
    [self setValue:FinderInfoGroupName(st.st_gid) forRow:@"group"];
    for (NSButton *box in _permissionButtons) {
        NSInteger bit = 8 - box.tag; // owner read is bit 8 of the mode (0400)
        box.state = (st.st_mode >> bit) & 1 ? NSControlStateValueOn : NSControlStateValueOff;
    }
    _lockedButton.state = (st.st_flags & UF_IMMUTABLE) ? NSControlStateValueOn : NSControlStateValueOff;
}

// Every file and folder inside counts as an item; the size is the files' sizes added up
- (void)countFolder
{
    _counting = YES;
    FinderInfoCancellation *cancellation = [[FinderInfoCancellation alloc] init];
    _cancellation = cancellation;
    NSURL *folder = _item;
    __weak FinderInfoPanelController *weakSelf = self;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
        int64_t bytes = 0, onDisk = 0, items = 0;
        struct stat own;
        if (lstat([folder fileSystemRepresentation], &own) == 0)
            onDisk += (int64_t) own.st_blocks * 512;
        NSDirectoryEnumerator *enumerator =
            [[NSFileManager defaultManager] enumeratorAtURL:folder
                                 includingPropertiesForKeys:@[ NSURLIsRegularFileKey, NSURLFileSizeKey ]
                                                    options:0
                                               errorHandler:^BOOL(NSURL *url, NSError *error) {
                                                   return YES;
                                               }];
        for (NSURL *url in enumerator) {
            if (atomic_load(&cancellation->cancelled))
                return;
            items++;
            struct stat st;
            if (lstat([url fileSystemRepresentation], &st) == 0)
                onDisk += (int64_t) st.st_blocks * 512;
            NSNumber *regular = nil, *size = nil;
            [url getResourceValue:&regular forKey:NSURLIsRegularFileKey error:NULL];
            if ([regular boolValue]) {
                [url getResourceValue:&size forKey:NSURLFileSizeKey error:NULL];
                bytes += [size longLongValue];
            }
        }
        dispatch_async(dispatch_get_main_queue(), ^{
            FinderInfoPanelController *controller = weakSelf;
            if (controller == nil || atomic_load(&cancellation->cancelled))
                return;
            NSString *count = items == 1 ? @"1 item" : [NSString stringWithFormat:@"%lld items", (long long) items];
            [controller setValue:[NSString stringWithFormat:@"%@ for %@", FinderInfoSize(onDisk, bytes), count] forRow:@"size"];
            controller->_counting = NO;
        });
    });
}

- (void)setValue:(NSString *)value forRow:(NSString *)row
{
    _values[row].stringValue = value;
}

- (NSString *)valueForRow:(NSString *)row
{
    return _values[row].stringValue;
}

#pragma mark Changing the item

// Renames the item to what the name field says; a name that can't be used, or a rename that fails, is told in a
// sheet and the old name comes back
- (void)nameCommitted:(id)sender
{
    NSString *name = _nameField.stringValue;
    if ([name isEqual:[_item lastPathComponent]])
        return;
    NSError *error = [FinderItemActions problemWithName:name forItem:_item];
    NSURL *renamed = nil;
    if (error == nil)
        renamed = [FinderItemActions renameItem:_item to:name error:&error];
    if (renamed == nil) {
        NSAlert *alert = [[NSAlert alloc] init];
        alert.alertStyle = NSAlertStyleWarning;
        alert.messageText = [error localizedDescription] ?: @"";
        alert.informativeText = [error localizedRecoverySuggestion] ?: @"";
        [alert addButtonWithTitle:@"OK"];
        [[FinderOperationQueue sharedQueue] runAlert:alert];
        _nameField.stringValue = [_item lastPathComponent];
        return;
    }
    [FinderInfoPanels() removeObjectForKey:_key];
    _item = renamed;
    _key = FinderInfoKey(renamed);
    FinderInfoPanels()[_key] = self;
    [self fillValues];
}

- (void)commentCommitted:(id)sender
{
    if (!FinderInfoWriteComment(_item, _commentsField.stringValue))
        _commentsField.stringValue = FinderInfoReadComment(_item) ?: @"";
}

- (void)lockedChanged:(id)sender
{
    struct stat st;
    if (lstat([_item fileSystemRepresentation], &st) == 0) {
        unsigned flags = _lockedButton.state == NSControlStateValueOn ? (st.st_flags | UF_IMMUTABLE) : (st.st_flags & ~UF_IMMUTABLE);
        chflags([_item fileSystemRepresentation], flags);
    }
    [self refreshAttributes];
}

- (void)permissionChanged:(id)sender
{
    struct stat st;
    if (lstat([_item fileSystemRepresentation], &st) == 0) {
        mode_t mode = st.st_mode & 07777;
        for (NSButton *box in _permissionButtons) {
            mode_t bit = (mode_t) 1 << (8 - box.tag);
            mode = box.state == NSControlStateValueOn ? (mode | bit) : (mode & ~bit);
        }
        chmod([_item fileSystemRepresentation], mode);
    }
    [self refreshAttributes];
}

- (void)ownerCommitted:(id)sender
{
    uint32_t uid = 0;
    if (FinderInfoParseID(_ownerField.stringValue, YES, &uid))
        chown([_item fileSystemRepresentation], uid, (gid_t) -1);
    [self refreshAttributes];
}

- (void)groupCommitted:(id)sender
{
    uint32_t gid = 0;
    if (FinderInfoParseID(_groupField.stringValue, NO, &gid))
        chown([_item fileSystemRepresentation], (uid_t) -1, gid);
    [self refreshAttributes];
}

#pragma mark Open with

- (void)openWithChosen:(id)sender
{
    NSURL *chosen = _openWithPopUp.selectedItem.representedObject;
    _changeAllButton.enabled = chosen != nil && !FinderSameApplication(chosen, _defaultApplication);
}

// Every file of this one's type opens with the chosen application, once the user agrees
- (void)changeAll:(id)sender
{
    NSURL *application = _openWithPopUp.selectedItem.representedObject;
    NSString *contentType = nil;
    [_item getResourceValue:&contentType forKey:NSURLTypeIdentifierKey error:NULL];
    NSString *identifier = application != nil ? [NSBundle bundleWithURL:application].bundleIdentifier : nil;
    if (identifier == nil || contentType == nil)
        return;

    NSAlert *alert = [[NSAlert alloc] init];
    alert.messageText = [NSString stringWithFormat:@"Are you sure you want to change all documents like this one to open with “%@”?",
                                                   [FinderContextMenu nameForApplication:application]];
    alert.informativeText = @"This change will be applied to all documents of this kind.";
    [alert addButtonWithTitle:@"Continue"];
    [alert addButtonWithTitle:@"Cancel"];
    if ([[FinderOperationQueue sharedQueue] runAlert:alert] != 0)
        return;
    if (LSSetDefaultRoleHandlerForContentType((__bridge CFStringRef) contentType, kLSRolesAll, (__bridge CFStringRef) identifier) != noErr)
        return;
    NSURL *preferred = nil;
    [FinderContextMenu applicationsForItem:_item defaultApplication:&preferred];
    _defaultApplication = preferred;
    for (NSMenuItem *entry in _openWithPopUp.itemArray) {
        NSURL *url = entry.representedObject;
        NSString *title = [FinderContextMenu nameForApplication:url];
        entry.title = FinderSameApplication(url, _defaultApplication) ? [title stringByAppendingString:@" (default)"] : title;
    }
    _changeAllButton.enabled = NO;
}

#pragma mark NSWindowDelegate

- (void)windowWillClose:(NSNotification *)notification
{
    if (_cancellation != nil)
        atomic_store(&_cancellation->cancelled, true);
    _counting = NO;
    // Released once nothing else holds it
    dispatch_async(dispatch_get_main_queue(), ^{
        [FinderInfoPanels() removeObjectForKey:self->_key];
    });
}

@end
