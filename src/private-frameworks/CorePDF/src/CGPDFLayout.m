/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CorePDF/CorePDF.h>
#import <CorePDF/PDFPageText.h>
#include <objc/runtime.h>

// QUIRK: the node types, the chain of nodes above the lines, what each getter returns and
// which characters a rectangle selects were found by calling macOS 26 with our own pages.
// Tier 2 (black-box), macOS 26, tests/src/corepdf_layout.m. The values of the types:
enum {
    DarlingPDFWord = 1,
    DarlingPDFLine = 514,
    DarlingPDFColumn = 515,
    DarlingPDFSection = 516,
    DarlingPDFDocumentRoot = 517,
    DarlingPDFParagraph = 1537,
    DarlingPDFRegion = 1538,
};

// Nodes are not CF objects on macOS either; they have their own retain and release.
@interface _DarlingPDFNode : NSObject
{
@public
    CFIndex _type, _z;
    CFRange _range;
    CGRect _bounds;
    CGFloat _rotation;
    NSMutableArray *_children;
}
@end

@implementation _DarlingPDFNode

- (instancetype)init
{
    if ((self = [super init])) {
        _bounds = CGRectNull;
        _children = [[NSMutableArray alloc] init];
    }
    return self;
}

- (void)dealloc
{
    [_children release];
    [super dealloc];
}

@end

static _DarlingPDFNode *newNode(CFIndex type)
{
    _DarlingPDFNode *node = [[[_DarlingPDFNode alloc] init] autorelease];
    node->_type = type;
    return node;
}

// The parent's text runs on to the end of the child's.
static void addChild(_DarlingPDFNode *parent, _DarlingPDFNode *child)
{
    if ([parent->_children count] == 0)
        parent->_range.location = child->_range.location;
    parent->_range.length = child->_range.location + child->_range.length - parent->_range.location;
    parent->_bounds = CGRectUnion(parent->_bounds, child->_bounds);
    parent->_z = MAX(parent->_z, child->_z);
    [parent->_children addObject:child];
}

// The words of the line in [start, end). Their bounds are in the frame of the text.
static _DarlingPDFNode *lineNode(PDFPageText *text, NSUInteger start, NSUInteger end, CFIndex z)
{
    NSString *string = [text string];
    NSCharacterSet *white = [NSCharacterSet whitespaceAndNewlineCharacterSet];
    _DarlingPDFNode *line = newNode(DarlingPDFLine);
    _DarlingPDFNode *word = nil;
    for (NSUInteger i = start; i <= end; i++) {
        if (i == end || [white characterIsMember:[string characterAtIndex:i]]) {
            if (word != nil)
                addChild(line, word);
            word = nil;
            continue;
        }
        if (word == nil) {
            word = newNode(DarlingPDFWord);
            word->_range.location = i;
            word->_rotation = [text angleAtIndex:i];
            word->_z = z;
            line->_rotation = word->_rotation;
        }
        word->_range.length = i + 1 - word->_range.location;
        word->_bounds = CGRectUnion(word->_bounds, [text textBoundsAtIndex:i]);
    }
    return line;
}

@interface _DarlingPDFLayout : NSObject
{
@public
    PDFPageText *_text;
    _DarlingPDFNode *_root;
}
- (instancetype)initWithPage:(CGPDFPageRef)page;
@end

@implementation _DarlingPDFLayout

- (instancetype)initWithPage:(CGPDFPageRef)page
{
    if (!(self = [super init]))
        return nil;
    _text = [[PDFPageText alloc] initWithPage:page];
    @autoreleasepool {
        NSString *string = [_text string];
        NSCharacterSet *white = [NSCharacterSet whitespaceAndNewlineCharacterSet];
        _DarlingPDFNode *column = newNode(DarlingPDFColumn);
        _DarlingPDFNode *paragraph = nil;
        CGRect previous = CGRectNull, paragraphBounds = CGRectNull;
        CGFloat previousAngle = 0;
        // GUESS: z counts UTF-16 units; macOS may count glyphs.
        CFIndex glyphs = 0;
        NSUInteger start = 0;
        for (NSUInteger i = 0; i <= [string length]; i++) {
            if (i < [string length] && [string characterAtIndex:i] != '\n')
                continue;
            CGRect bounds = CGRectNull;
            for (NSUInteger u = start; u < i; u++) {
                if (![white characterIsMember:[string characterAtIndex:u]]) {
                    bounds = CGRectUnion(bounds, [_text boundsAtIndex:u]);
                    glyphs++;
                }
            }
            if (!CGRectIsNull(bounds)) {
                // The z of a line, and of its words, is the drawing order of its last glyph.
                _DarlingPDFNode *line = lineNode(_text, start, i, glyphs - 1);
                // GUESS: a paragraph ends where the lines are more than a line height apart.
                CGFloat gap = MAX(CGRectGetMinY(previous) - CGRectGetMaxY(bounds),
                    CGRectGetMinY(bounds) - CGRectGetMaxY(previous));
                if (paragraph == nil || line->_rotation != previousAngle || gap > bounds.size.height) {
                    if (paragraph != nil)
                        addChild(column, paragraph);
                    paragraph = newNode(DarlingPDFParagraph);
                    paragraphBounds = CGRectNull;
                }
                // Above the line, bounds are in page space.
                paragraphBounds = CGRectUnion(paragraphBounds, bounds);
                addChild(paragraph, line);
                paragraph->_bounds = paragraphBounds;
                previousAngle = line->_rotation;
                previous = bounds;
            }
            start = i + 1;
        }

        // root, region, region of the whole page, section, column, paragraphs
        _DarlingPDFNode *pageRegion = newNode(DarlingPDFRegion);
        if (paragraph != nil) {
            addChild(column, paragraph);
            _DarlingPDFNode *section = newNode(DarlingPDFSection);
            addChild(section, column);
            addChild(pageRegion, section);
        }
        // GUESS: the crop box; the two boxes were equal where macOS was observed.
        pageRegion->_bounds = CGPDFPageGetBoxRect(page, kCGPDFCropBox);
        _DarlingPDFNode *region = newNode(DarlingPDFRegion);
        addChild(region, pageRegion);
        region->_bounds = paragraph != nil ? column->_bounds : pageRegion->_bounds;
        _root = newNode(DarlingPDFDocumentRoot);
        addChild(_root, region);
        [_root retain];
    }
    return self;
}

- (void)dealloc
{
    [_text release];
    [_root release];
    [super dealloc];
}

@end

static char layoutKey;

CGPDFLayoutRef CGPDFPageGetLayout(CGPDFPageRef page)
{
    if (page == NULL)
        return NULL;
    @synchronized ((id)page) {
        _DarlingPDFLayout *layout = objc_getAssociatedObject((id)page, &layoutKey);
        if (layout == nil) {
            layout = [[_DarlingPDFLayout alloc] initWithPage:page];
            objc_setAssociatedObject((id)page, &layoutKey, layout, OBJC_ASSOCIATION_RETAIN);
            [layout release];
        }
        return layout;
    }
}

void CGPDFPageRemoveLayout(CGPDFPageRef page)
{
    if (page == NULL)
        return;
    @synchronized ((id)page) {
        objc_setAssociatedObject((id)page, &layoutKey, nil, OBJC_ASSOCIATION_RETAIN);
    }
}

PDFPageText *_darlingPDFLayoutText(CGPDFLayoutRef layout)
{
    return ((_DarlingPDFLayout *)layout)->_text;
}

CGPDFNodeRef CGPDFLayoutGetRootNode(CGPDFLayoutRef layout)
{
    return layout == NULL ? NULL : (CGPDFNodeRef)((_DarlingPDFLayout *)layout)->_root;
}

CGRect CGPDFLayoutGetCharacterBounds(CGPDFLayoutRef layout, CFIndex index)
{
    if (layout == NULL)
        return CGRectNull;
    PDFPageText *text = ((_DarlingPDFLayout *)layout)->_text;
    if (index < 0 || (NSUInteger)index >= [[text string] length])
        return CGRectNull;
    return [text textBoundsAtIndex:index];
}

#define NODE(node) ((_DarlingPDFNode *)(node))

CGPDFNodeRef CGPDFNodeRetain(CGPDFNodeRef node)
{
    return (CGPDFNodeRef)[NODE(node) retain];
}

void CGPDFNodeRelease(CGPDFNodeRef node)
{
    [NODE(node) release];
}

CFIndex CGPDFNodeGetType(CGPDFNodeRef node)
{
    return node == NULL ? 0 : NODE(node)->_type;
}

CFIndex CGPDFNodeGetChildCount(CGPDFNodeRef node)
{
    return node == NULL ? 0 : [NODE(node)->_children count];
}

CGPDFNodeRef CGPDFNodeGetChild(CGPDFNodeRef node, CFIndex index)
{
    if (index < 0 || index >= CGPDFNodeGetChildCount(node))
        return NULL;
    return (CGPDFNodeRef)[NODE(node)->_children objectAtIndex:index];
}

CGRect CGPDFNodeGetBounds(CGPDFNodeRef node)
{
    return node == NULL ? CGRectNull : NODE(node)->_bounds;
}

// Radians. Only lines and words have one; the nodes above them report 0.
CGFloat CGPDFNodeGetRotation(CGPDFNodeRef node)
{
    return node == NULL ? 0 : NODE(node)->_rotation;
}

CFIndex CGPDFNodeGetZ(CGPDFNodeRef node)
{
    return node == NULL ? 0 : NODE(node)->_z;
}

CFRange CGPDFNodeGetTextRange(CGPDFNodeRef node)
{
    return node == NULL ? CFRangeMake(0, 0) : NODE(node)->_range;
}
