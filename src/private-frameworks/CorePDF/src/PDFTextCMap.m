/*
 This file is part of Darling.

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

#import "PDFTextCMap.h"

// Limits against hostile files, tested in tests/src/pdfkit_text.m. A target has at most 512
// bytes (ISO 32000-1 9.10.3).
static const NSUInteger PDFTextMaxCMapRanges = 8192;
static const NSUInteger PDFTextMaxCMapCharacters = 65536;
static const size_t PDFTextMaxCMapTarget = 512;

typedef struct {
    uint32_t first, last;
} CodeRange;

typedef struct {
    uint8_t low[4], high[4];
    size_t length;
} CodeSpace;

static NSString *stringOfTarget(CGPDFStringRef target)
{
    if (CGPDFStringGetLength(target) > PDFTextMaxCMapTarget)
        return nil;
    return [[[NSString alloc] initWithBytes:CGPDFStringGetBytePtr(target) length:CGPDFStringGetLength(target)
        encoding:NSUTF16BigEndianStringEncoding] autorelease];
}

@interface PDFTextCMap ()
- (void)_addCodeSpaceFrom:(CGPDFStringRef)low to:(CGPDFStringRef)high;
- (void)_addCode:(CGPDFStringRef)code target:(CGPDFObjectRef)target;
- (void)_addRangeFrom:(CGPDFStringRef)first to:(CGPDFStringRef)last target:(CGPDFObjectRef)target;
@end

// A ToUnicode CMap (9.10.3) is read with the PDF scanner: each end operator finds its entries
// on the stack, the last one on top.
static void endCodeSpaceRange(CGPDFScannerRef scanner, void *info)
{
    CGPDFStringRef low, high;
    while (CGPDFScannerPopString(scanner, &high) && CGPDFScannerPopString(scanner, &low))
        [(PDFTextCMap *)info _addCodeSpaceFrom:low to:high];
}

static void endBFChar(CGPDFScannerRef scanner, void *info)
{
    CGPDFObjectRef target;
    CGPDFStringRef code;
    while (CGPDFScannerPopObject(scanner, &target) && CGPDFScannerPopString(scanner, &code))
        [(PDFTextCMap *)info _addCode:code target:target];
}

static void endBFRange(CGPDFScannerRef scanner, void *info)
{
    CGPDFObjectRef target;
    CGPDFStringRef first, last;
    while (CGPDFScannerPopObject(scanner, &target) && CGPDFScannerPopString(scanner, &last) &&
            CGPDFScannerPopString(scanner, &first))
        [(PDFTextCMap *)info _addRangeFrom:first to:last target:target];
}

@implementation PDFTextCMap

- (void)_addCodeSpaceFrom:(CGPDFStringRef)low to:(CGPDFStringRef)high
{
    CodeSpace space = { {0}, {0}, CGPDFStringGetLength(low) };
    if (space.length < 1 || space.length > 4 || CGPDFStringGetLength(high) != space.length ||
            [_codeSpaces length] / sizeof(space) >= PDFTextMaxCMapRanges)
        return;
    memcpy(space.low, CGPDFStringGetBytePtr(low), space.length);
    memcpy(space.high, CGPDFStringGetBytePtr(high), space.length);
    [_codeSpaces appendBytes:&space length:sizeof(space)];
}

- (void)_addCode:(CGPDFStringRef)code target:(CGPDFObjectRef)target
{
    CGPDFStringRef string;
    if ([_characters count] >= PDFTextMaxCMapCharacters ||
            !CGPDFObjectGetValue(target, kCGPDFObjectTypeString, &string))
        return;
    NSString *text = stringOfTarget(string);
    if (text != nil)
        [_characters setObject:text forKey:[NSNumber numberWithUnsignedInt:
            PDFTextCodeOfBytes(CGPDFStringGetBytePtr(code), CGPDFStringGetLength(code))]];
}

// A range stays a range: it may span every code there is.
- (void)_addRangeFrom:(CGPDFStringRef)first to:(CGPDFStringRef)last target:(CGPDFObjectRef)target
{
    CodeRange range = {
        PDFTextCodeOfBytes(CGPDFStringGetBytePtr(first), CGPDFStringGetLength(first)),
        PDFTextCodeOfBytes(CGPDFStringGetBytePtr(last), CGPDFStringGetLength(last))
    };
    if ([_rangeTargets count] >= PDFTextMaxCMapRanges)
        return;
    id value = nil;
    CGPDFStringRef string;
    CGPDFArrayRef array;
    if (CGPDFObjectGetValue(target, kCGPDFObjectTypeString, &string)) {
        value = stringOfTarget(string);
    } else if (CGPDFObjectGetValue(target, kCGPDFObjectTypeArray, &array)) {
        value = [NSMutableArray array];
        for (size_t i = 0; i < CGPDFArrayGetCount(array) && i <= range.last - range.first; i++) {
            NSString *text = CGPDFArrayGetString(array, i, &string) ? stringOfTarget(string) : nil;
            [value addObject:text ?: @"\uFFFD"];
        }
    }
    if (value == nil || range.last < range.first)
        return;
    [_ranges appendBytes:&range length:sizeof(range)];
    [_rangeTargets addObject:value];
}

- (instancetype)initWithStream:(CGPDFStreamRef)stream
{
    if (!(self = [super init]))
        return nil;
    _characters = [[NSMutableDictionary alloc] init];
    _ranges = [[NSMutableData alloc] init];
    _rangeTargets = [[NSMutableArray alloc] init];
    _codeSpaces = [[NSMutableData alloc] init];

    CGPDFContentStreamRef content = CGPDFContentStreamCreateWithStream(stream, NULL, NULL);
    CGPDFOperatorTableRef table = CGPDFOperatorTableCreate();
    CGPDFOperatorTableSetCallback(table, "endcodespacerange", endCodeSpaceRange);
    CGPDFOperatorTableSetCallback(table, "endbfchar", endBFChar);
    CGPDFOperatorTableSetCallback(table, "endbfrange", endBFRange);
    CGPDFScannerRef scanner = CGPDFScannerCreate(content, table, self);
    @try {
        CGPDFScannerScan(scanner);
    } @finally {
        CGPDFScannerRelease(scanner);
        CGPDFOperatorTableRelease(table);
        CGPDFContentStreamRelease(content);
    }
    return self;
}

- (void)dealloc
{
    [_characters release];
    [_ranges release];
    [_rangeTargets release];
    [_codeSpaces release];
    [super dealloc];
}

- (NSString *)stringForCode:(uint32_t)code
{
    NSString *text = [_characters objectForKey:[NSNumber numberWithUnsignedInt:code]];
    if (text != nil)
        return text;
    const CodeRange *ranges = [_ranges bytes];
    for (NSUInteger i = [_rangeTargets count]; i-- > 0; ) {
        if (code < ranges[i].first || code > ranges[i].last)
            continue;
        id target = [_rangeTargets objectAtIndex:i];
        uint32_t offset = code - ranges[i].first;
        if ([target isKindOfClass:[NSArray class]])
            return offset < [target count] ? [target objectAtIndex:offset] : @"\uFFFD";
        NSUInteger length = [target length];
        if (length == 0)
            return target;
        unichar last = [target characterAtIndex:length - 1] + offset;
        return [[target substringToIndex:length - 1] stringByAppendingString:
            [NSString stringWithCharacters:&last length:1]];
    }
    return nil;
}

- (size_t)codeLengthForBytes:(const uint8_t *)bytes length:(size_t)length
{
    const CodeSpace *spaces = [_codeSpaces bytes];
    for (size_t i = 0; i < [_codeSpaces length] / sizeof(CodeSpace); i++) {
        size_t matched = 0;
        while (matched < spaces[i].length && matched < length && bytes[matched] >= spaces[i].low[matched] &&
                bytes[matched] <= spaces[i].high[matched])
            matched++;
        if (matched == spaces[i].length) {
            return matched;
        }
    }
    return 0;
}

@end
