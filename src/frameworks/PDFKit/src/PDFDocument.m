/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import "PDFViewInternal.h"
#import <PDFKit/PDFDocument.h>
#import <PDFKit/PDFPage.h>
#import "PDFPageInternal.h"
#import "PDFSelectionInternal.h"
#import "PDFLimits.h"
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>
#include <limits.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/pdfkit_documented_constants.m
PDFDocumentWriteOption const PDFDocumentAccessPermissionsOption = @"PDFDocumentAccessPermissionsOption";
NSNotificationName const PDFDocumentDidBeginPageWriteNotification = @"PDFDidBeginPageWrite";
NSNotificationName const PDFDocumentDidBeginWriteNotification = @"PDFDidBeginDocumentWrite";
NSNotificationName const PDFDocumentDidEndPageWriteNotification = @"PDFDidEndPageWrite";
NSNotificationName const PDFDocumentDidEndWriteNotification = @"PDFDidEndDocumentWrite";
NSNotificationName const PDFDocumentDidFindMatchNotification = @"PDFDidFindMatch";
NSString * const PDFDocumentFoundSelectionKey = @"PDFDocumentFoundSelection";
PDFDocumentWriteOption const PDFDocumentOwnerPasswordOption = @"PDFDocumentOwnerPasswordOption";
NSString * const PDFDocumentPageIndexKey = @"PDFDocumentPageIndex";
PDFDocumentAttribute const PDFDocumentProducerAttribute = @"Producer";
PDFDocumentWriteOption const PDFDocumentUserPasswordOption = @"PDFDocumentUserPasswordOption";

PDFDocumentAttribute const PDFDocumentAuthorAttribute = @"Author";
PDFDocumentAttribute const PDFDocumentCreationDateAttribute = @"CreationDate";
PDFDocumentAttribute const PDFDocumentKeywordsAttribute = @"Keywords";
PDFDocumentAttribute const PDFDocumentTitleAttribute = @"Title";

// The documentation gives no string values for these three attributes. They are the PDF Info
// dictionary key names (Creator, Subject and, as in ISO 32000, ModDate), as macOS 26.7.3 and
// 10.14.4 report (black-box observation). Test: tests/src/pdfkit_constants.m
PDFDocumentAttribute const PDFDocumentCreatorAttribute = @"Creator";
PDFDocumentAttribute const PDFDocumentModificationDateAttribute = @"ModDate";
PDFDocumentAttribute const PDFDocumentSubjectAttribute = @"Subject";

// The documentation gives no string values for these write options. macOS 26.7.3 reports the symbol
// name as the value, like the other PDFDocument options (black-box observation); the constants are
// absent on 10.14.4 and are provided here regardless. Test: tests/src/pdfkit_constants.m
PDFDocumentWriteOption const PDFDocumentBurnInAnnotationsOption = @"PDFDocumentBurnInAnnotationsOption";
PDFDocumentWriteOption const PDFDocumentOptimizeImagesForScreenOption = @"PDFDocumentOptimizeImagesForScreenOption";
PDFDocumentWriteOption const PDFDocumentSaveImagesAsJPEGOption = @"PDFDocumentSaveImagesAsJPEGOption";
PDFDocumentWriteOption const PDFDocumentSaveTextFromOCROption = @"PDFDocumentSaveTextFromOCROption";
// Exported string observed via dlsym on Apple PDFKit. Test: tests/src/pdfkit_preview_constants.m
PDFDocumentWriteOption const kPDFDocumentWriteOption_UseAppendMode = @"PDFDocumentWriteOption_UseAppendMode";

// The documentation gives no string values for these notification names. They are the strings macOS
// 26.7.3 and 10.14.4 report for these constants (black-box observation); they do not follow the
// symbol names. Test: tests/src/pdfkit_constants.m
NSNotificationName const PDFDocumentDidBeginFindNotification = @"PDFDidBeginDocumentFind";
NSNotificationName const PDFDocumentDidBeginPageFindNotification = @"PDFDidBeginPageFind";
NSNotificationName const PDFDocumentDidEndFindNotification = @"PDFDidEndDocumentFind";
NSNotificationName const PDFDocumentDidEndPageFindNotification = @"PDFDidEndPageFind";
NSNotificationName const PDFDocumentDidUnlockNotification = @"PDFDocumentDidUnlock";

static void loadInfoString(CGPDFDictionaryRef info, const char *pdfKey,
                           PDFDocumentAttribute attrKey, NSMutableDictionary *dest)
{
    CGPDFStringRef pdfStr = NULL;
    if (!CGPDFDictionaryGetString(info, pdfKey, &pdfStr) || pdfStr == NULL)
        return;
    CFStringRef text = CGPDFStringCopyTextString(pdfStr);
    if (text != NULL) {
        [dest setObject:(NSString *)text forKey:attrKey];
        CFRelease(text);
    }
}

static void loadInfoDate(CGPDFDictionaryRef info, const char *pdfKey,
                         PDFDocumentAttribute attrKey, NSMutableDictionary *dest)
{
    CGPDFStringRef pdfStr = NULL;
    if (!CGPDFDictionaryGetString(info, pdfKey, &pdfStr) || pdfStr == NULL)
        return;
    CFDateRef date = CGPDFStringCopyDate(pdfStr);
    if (date != NULL) {
        [dest setObject:(NSDate *)date forKey:attrKey];
        CFRelease(date);
    }
}

// Keywords are a few words each document lists. Every part of the text between separators is made a string of its
// own, so no more parts than this are read.
static const NSUInteger maximumKeywordParts = 10000;

static void loadInfoKeywords(CGPDFDictionaryRef info, NSMutableDictionary *dest, unsigned *limitsLogged)
{
    CGPDFStringRef pdfStr = NULL;
    if (!CGPDFDictionaryGetString(info, "Keywords", &pdfStr) || pdfStr == NULL)
        return;
    CFStringRef raw = CGPDFStringCopyTextString(pdfStr);
    if (raw == NULL)
        return;
    NSCharacterSet *seps = [NSCharacterSet characterSetWithCharactersInString:@",;"];
    NSCharacterSet *ws = [NSCharacterSet whitespaceAndNewlineCharacterSet];
    NSString *text = (NSString *)raw;
    NSUInteger length = [text length], start = 0;
    NSMutableArray *keywords = [[NSMutableArray alloc] init];
    for (NSUInteger parts = 0; start < length; parts++) {
        if (parts == maximumKeywordParts) {
            DarlingPDFNoteLimit(limitsLogged, DarlingPDFLimitKeywords);
            break;
        }
        NSRange separator = [text rangeOfCharacterFromSet:seps options:0 range:NSMakeRange(start, length - start)];
        NSUInteger end = separator.location == NSNotFound ? length : separator.location;
        NSString *part = [text substringWithRange:NSMakeRange(start, end - start)];
        start = end + 1;
        NSString *trimmed = [part stringByTrimmingCharactersInSet:ws];
        if ([trimmed length] > 0)
            [keywords addObject:trimmed];
    }
    if ([keywords count] > 0) {
        NSArray *immutableKeywords = [keywords copy];
        [dest setObject:immutableKeywords forKey:PDFDocumentKeywordsAttribute];
        [immutableKeywords release];
    }
    [keywords release];
    CFRelease(raw);
}

@implementation PDFDocumentReader

- (instancetype)initWithDocumentRef:(CGPDFDocumentRef)documentRef
{
    if ((self = [super init])) {
        _documentRef = CGPDFDocumentRetain(documentRef);
        _pageTexts = [[NSCache alloc] init];
        [_pageTexts setCountLimit:200];
    }
    return self;
}

- (void)dealloc
{
    [_find release];
    [_pageTexts release];
    CGPDFDocumentRelease(_documentRef);
    [super dealloc];
}

@end

// cocotron: a second password for an open document, which unlockWithPassword: would lock if it were wrong
@interface NSObject (O2PDFDocumentOwnerPassword)
- (BOOL)addOwnerPassword:(const char *)password;
@end

@implementation PDFDocument

- (PDFDocumentReader *)_reader
{
    return _reader;
}

// NO when the page count cannot be true: macOS 10.14.4 gives no document for a /Count
// of -1 or of 2000000000 over a single page.
- (BOOL)_populatePages
{
    size_t count = (_documentRef != NULL) ? CGPDFDocumentGetNumberOfPages(_documentRef) : 0;
    // O2PDFDocument -pageCount returns signed int; negative /Count wraps to huge size_t.
    // A locked document gives no pages to check.
    BOOL locked = _documentRef != NULL && !CGPDFDocumentIsUnlocked(_documentRef);
    if (count > (size_t)INT_MAX || (count > 0 && !locked && CGPDFDocumentGetPage(_documentRef, count) == NULL))
        return NO;
    // CoreGraphics gives no pages for a negative /Count.
    CGPDFDictionaryRef catalog = _documentRef != NULL && !locked ? CGPDFDocumentGetCatalog(_documentRef) : NULL;
    CGPDFDictionaryRef tree = NULL;
    CGPDFInteger declared = 0;
    if (catalog != NULL && CGPDFDictionaryGetDictionary(catalog, "Pages", &tree) &&
        CGPDFDictionaryGetInteger(tree, "Count", &declared) && declared < 0)
        return NO;
    _pages = [[NSMutableArray alloc] initWithCapacity:count];
    NSNull *placeholder = [NSNull null];
    for (size_t i = 0; i < count; i++)
        [_pages addObject:placeholder];
    return YES;
}

- (instancetype)init
{
    if ((self = [super init])) {
        _pages = [[NSMutableArray alloc] init];
        _reader = [[PDFDocumentReader alloc] initWithDocumentRef:NULL];
    }
    return self;
}

- (instancetype)initWithURL:(NSURL *)url
{
    if (url == nil) {
        [self release];
        return nil;
    }
    CGPDFDocumentRef docRef = CGPDFDocumentCreateWithURL((CFURLRef)url);
    if (docRef == NULL) {
        [self release];
        return nil;
    }
    if ((self = [super init])) {
        _documentRef = docRef;
        _reader = [[PDFDocumentReader alloc] initWithDocumentRef:docRef];
        _documentURL = [url copy];
        if (![self _populatePages]) {
            [self release];
            return nil;
        }
    } else {
        CGPDFDocumentRelease(docRef);
    }
    return self;
}

- (instancetype)initWithData:(NSData *)data
{
    if (data == nil || [data length] == 0) {
        [self release];
        return nil;
    }
    NSData *snapshot = [data copy];
    if (snapshot == nil) {
        [self release];
        return nil;
    }
    CGDataProviderRef provider = CGDataProviderCreateWithCFData((CFDataRef)snapshot);
    [snapshot release];
    if (provider == NULL) {
        [self release];
        return nil;
    }
    CGPDFDocumentRef docRef = CGPDFDocumentCreateWithProvider(provider);
    CGDataProviderRelease(provider);
    if (docRef == NULL) {
        [self release];
        return nil;
    }
    if ((self = [super init])) {
        _documentRef = docRef;
        _reader = [[PDFDocumentReader alloc] initWithDocumentRef:docRef];
        if (![self _populatePages]) {
            [self release];
            return nil;
        }
    } else {
        CGPDFDocumentRelease(docRef);
    }
    return self;
}

- (void)dealloc
{
    objc_storeWeak(&_delegate, nil);
    [_pages release];
    [_attributes release];
    [_documentURL release];
    [_reader release];
    if (_documentRef != NULL) {
        CGPDFDocumentRelease(_documentRef);
        _documentRef = NULL;
    }
    [super dealloc];
}

- (NSURL *)documentURL
{
    return _documentURL;
}

- (CGPDFDocumentRef)documentRef
{
    return _documentRef;
}

- (NSDictionary *)_darlingFileAttributes
{
    NSMutableDictionary *dict = [NSMutableDictionary dictionary];
    CGPDFDictionaryRef info = (_documentRef != NULL) ? CGPDFDocumentGetInfo(_documentRef) : NULL;
    if (info != NULL) {
        loadInfoString(info, "Title", PDFDocumentTitleAttribute, dict);
        loadInfoString(info, "Author", PDFDocumentAuthorAttribute, dict);
        loadInfoString(info, "Subject", PDFDocumentSubjectAttribute, dict);
        loadInfoString(info, "Creator", PDFDocumentCreatorAttribute, dict);
        loadInfoString(info, "Producer", PDFDocumentProducerAttribute, dict);
        loadInfoKeywords(info, dict, &_reader->_limitsLogged);
        loadInfoDate(info, "CreationDate", PDFDocumentCreationDateAttribute, dict);
        loadInfoDate(info, "ModDate", PDFDocumentModificationDateAttribute, dict);
    }
    return dict;
}

// Observed on macOS 10.14.4: a document without /Info (also one made with -init) has an
// empty dictionary, a locked one nil, and setting nil leaves the file's own attributes.
- (NSDictionary *)documentAttributes
{
    if ([self isLocked])
        return nil;
    @synchronized (_reader) {
        if (!_attributesLoaded) {
            _attributesLoaded = YES;
            _attributes = [[self _darlingFileAttributes] mutableCopy];
        }
    }
    return [[_attributes copy] autorelease];
}

- (void)setDocumentAttributes:(NSDictionary *)documentAttributes
{
    NSMutableDictionary *next = [documentAttributes mutableCopy];
    [_attributes release];
    _attributes = next;
    _attributesLoaded = (next != nil);
}

- (NSInteger)majorVersion
{
    int major = 0;
    @synchronized (_reader) {
        if (_documentRef != NULL)
            CGPDFDocumentGetVersion(_documentRef, &major, NULL);
    }
    return major;
}

- (NSInteger)minorVersion
{
    int minor = 0;
    @synchronized (_reader) {
        if (_documentRef != NULL)
            CGPDFDocumentGetVersion(_documentRef, NULL, &minor);
    }
    return minor;
}

- (BOOL)isEncrypted
{
    @synchronized (_reader) {
        return (_documentRef != NULL) && CGPDFDocumentIsEncrypted(_documentRef);
    }
}

- (BOOL)isLocked
{
    @synchronized (_reader) {
        return (_documentRef != NULL) && !CGPDFDocumentIsUnlocked(_documentRef);
    }
}

- (BOOL)unlockWithPassword:(NSString *)password
{
    if (_documentRef == NULL)
        return NO;
    const char *cPassword = (password != nil) ? [password UTF8String] : "";
    BOOL unlocked;
    @synchronized (_reader) {
        if (CGPDFDocumentIsUnlocked(_documentRef)) {
            // A later password can add the owner's rights (macOS 26.7.3, run 53087713482); a wrong one changes
            // nothing, and none is kept.
            if (CGPDFDocumentIsEncrypted(_documentRef))
                [(id)_documentRef addOwnerPassword:cPassword];
            return YES;
        }
        unlocked = CGPDFDocumentUnlockWithPassword(_documentRef, cPassword);
        if (unlocked) {
            // The page count of a locked document may not have been readable.
            [_pages release];
            _pages = nil;
            if (![self _populatePages])
                _pages = [[NSMutableArray alloc] init];
        }
    }
    if (unlocked) {
        // the pages are other ones, which observers before a view's own may already ask the view about
        DarlingPDFGeometryGeneration++;
        [[NSNotificationCenter defaultCenter] postNotificationName:PDFDocumentDidUnlockNotification
                                                            object:self];
        return YES;
    }
    return NO;
}

- (BOOL)allowsPrinting
{
    @synchronized (_reader) {
        // A new document allows it (macOS 26.7.3, run 53087713482).
        return (_documentRef == NULL) || CGPDFDocumentAllowsPrinting(_documentRef);
    }
}

- (BOOL)allowsCopying
{
    @synchronized (_reader) {
        // A new document allows it (macOS 26.7.3, run 53087713482).
        return (_documentRef == NULL) || CGPDFDocumentAllowsCopying(_documentRef);
    }
}

// Observed on macOS 26.7.3: an NSIndexSet, the same on each call. Stub: Darling reads no bookmarks, so it is empty.
- (NSIndexSet *)bookmarkedPages
{
    static NSIndexSet *none;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ none = [[NSIndexSet alloc] init]; });
    return none;
}

- (NSUInteger)pageCount
{
    return (_pages != nil) ? [_pages count] : 0;
}

- (Class)pageClass
{
    return [PDFPage class];
}

// Locked: two threads that ask for one page get the same object.
- (PDFPage *)pageAtIndex:(NSUInteger)index
{
    @synchronized (_reader) {
        if (_pages == nil || index >= [_pages count])
            return nil;
        id entry = [_pages objectAtIndex:index];
        if (entry != [NSNull null])
            return [[entry retain] autorelease];
        CGPDFPageRef cgPage = (_documentRef != NULL) ? CGPDFDocumentGetPage(_documentRef, index + 1) : NULL;
        PDFPage *page = nil;
        if (cgPage != NULL)
            page = [[[self pageClass] alloc] _initWithCGPDFPage:cgPage document:self];
        else if ([self isLocked]) {
            // A locked document still has its pages, with nothing to read in them.
            page = [[[self pageClass] alloc] init];
            [page _setDocument:self];
        }
        if (page == nil)
            return nil;
        [page _setPageIndex:index];
        [_pages replaceObjectAtIndex:index withObject:page];
        return [page autorelease];
    }
}

- (NSUInteger)indexForPage:(PDFPage *)page
{
    if (page == nil || _pages == nil)
        return NSNotFound;
    NSUInteger count = [_pages count];
    for (NSUInteger i = 0; i < count; i++) {
        if ([_pages objectAtIndex:i] == page)
            return i;
    }
    return NSNotFound;
}

// The string of the selection of the entire document, with each page read once.
- (NSString *)string
{
    if ([self isLocked])
        return nil;
    NSMutableString *result = [NSMutableString string];
    NSUInteger count = [self pageCount];
    for (NSUInteger i = 0; i < count; i++) {
        @autoreleasepool {
            PDFAppendText(result, [[self pageAtIndex:i] string]);
        }
    }
    return result;
}

- (PDFSelection *)selectionForEntireDocument
{
    PDFSelection *selection = [[[PDFSelection alloc] initWithDocument:self] autorelease];
    NSUInteger count = [self pageCount];
    for (NSUInteger i = 0; i < count; i++) {
        @autoreleasepool {
            [selection _addRange:NSMakeRange(0, NSUIntegerMax) onPage:[self pageAtIndex:i]];
        }
    }
    return [[selection pages] count] > 0 ? selection : nil;
}

// The comparison options a search takes; anchored and regular expression searches are not offered.
static const NSStringCompareOptions PDFFindOptions = NSCaseInsensitiveSearch | NSLiteralSearch |
    NSDiacriticInsensitiveSearch | NSWidthInsensitiveSearch;

- (PDFSelection *)_selectionWithRange:(NSRange)range onPage:(PDFPage *)page
{
    PDFSelection *selection = [[[PDFSelection alloc] initWithDocument:self] autorelease];
    [selection _addRange:range onPage:page];
    return selection;
}

- (void)_addMatchesOfString:(NSString *)string options:(NSStringCompareOptions)options
                     onPage:(PDFPage *)page to:(NSMutableArray *)found
{
    NSString *text = [page string];
    for (NSUInteger start = 0; [string length] > 0 && start < [text length]; ) {
        NSRange match = [text rangeOfString:string options:options & PDFFindOptions
                                      range:NSMakeRange(start, [text length] - start)];
        if (match.location == NSNotFound)
            break;
        match.length = MAX(match.length, 1);
        [found addObject:[self _selectionWithRange:match onPage:page]];
        start = NSMaxRange([text rangeOfComposedCharacterSequencesForRange:match]);
    }
}

- (NSArray *)findString:(NSString *)string withOptions:(NSStringCompareOptions)options
{
    NSMutableArray *found = [NSMutableArray array];
    NSUInteger count = [self pageCount];
    if ([string length] == 0)
        return found;
    for (NSUInteger i = 0; i < count; i++) {
        @autoreleasepool {
            [self _addMatchesOfString:string options:options onPage:[self pageAtIndex:i] to:found];
        }
    }
    return found;
}

// The first match after the selection, or before it when searching backwards. No wrapping around.
- (PDFSelection *)findString:(NSString *)string
               fromSelection:(PDFSelection *)selection
                 withOptions:(NSStringCompareOptions)options
{
    NSUInteger count = [self pageCount];
    if ([string length] == 0 || count == 0)
        return nil;
    BOOL backwards = (options & NSBackwardsSearch) != 0;
    NSUInteger index = backwards ? count - 1 : 0;
    PDFPage *from = nil;
    NSUInteger location = 0;
    if ([selection _getPage:&from location:&location atEnd:!backwards] && [self pageAtIndex:[from _pageIndex]] == from)
        index = [from _pageIndex];
    else
        from = nil;
    // backwards, an index below 0 wraps to one that is not below count
    for (; index < count; index += backwards ? -1 : 1) {
        PDFSelection *result = nil;
        @autoreleasepool {
            PDFPage *page = [self pageAtIndex:index];
            NSString *text = [page string];
            NSRange within = NSMakeRange(0, [text length]);
            if (page != nil && page == from) {
                NSUInteger edge = MIN(location, within.length);
                within = backwards ? NSMakeRange(0, edge) : NSMakeRange(edge, within.length - edge);
            }
            if (within.length > 0) {
                NSRange match = [text rangeOfString:string
                    options:options & (PDFFindOptions | NSBackwardsSearch) range:within];
                if (match.location != NSNotFound) {
                    match.length = MAX(match.length, 1);
                    result = [[self _selectionWithRange:match onPage:page] retain];
                }
            }
        }
        if (result != nil)
            return [result autorelease];
    }
    return nil;
}

// From one character to another, both included, in either order.
- (PDFSelection *)selectionFromPage:(PDFPage *)startPage atCharacterIndex:(NSUInteger)startCharacter
                             toPage:(PDFPage *)endPage atCharacterIndex:(NSUInteger)endCharacter
{
    NSUInteger first = [startPage _pageIndex], last = [endPage _pageIndex];
    if (startPage == nil || endPage == nil || [self pageAtIndex:first] != startPage ||
            [self pageAtIndex:last] != endPage)
        return nil;
    if (first > last || (first == last && startCharacter > endCharacter)) {
        NSUInteger index = first, character = startCharacter;
        first = last;
        last = index;
        startCharacter = endCharacter;
        endCharacter = character;
    }
    PDFSelection *selection = [[[PDFSelection alloc] initWithDocument:self] autorelease];
    for (NSUInteger i = first; i <= last; i++) {
        @autoreleasepool {
            PDFPage *page = [self pageAtIndex:i];
            NSUInteger start = i == first ? startCharacter : 0;
            NSUInteger length = [[page string] length];
            NSUInteger end = i == last && endCharacter < length ? endCharacter + 1 : length;
            if (end > start)
                [selection _addRange:NSMakeRange(start, end - start) onPage:page];
        }
    }
    return [[selection pages] count] > 0 ? selection : nil;
}

// On one page, as the page does it. Over several, in reading order: from the start point to the end
// of its page, the pages between, and the last page up to the end point.
- (PDFSelection *)selectionFromPage:(PDFPage *)startPage atPoint:(CGPoint)startPoint
                             toPage:(PDFPage *)endPage atPoint:(CGPoint)endPoint
{
    NSUInteger first = [startPage _pageIndex], last = [endPage _pageIndex];
    if (startPage == nil || endPage == nil || [self pageAtIndex:first] != startPage ||
            [self pageAtIndex:last] != endPage)
        return nil;
    if (first == last)
        return [startPage selectionFromPoint:startPoint toPoint:endPoint];
    if (first > last)
        return [self selectionFromPage:endPage atPoint:endPoint toPage:startPage atPoint:startPoint];

    NSUInteger start = [startPage _characterIndexFromPoint:startPoint atEnd:NO];
    NSUInteger end = [endPage _characterIndexFromPoint:endPoint atEnd:YES];
    if (end == NSNotFound) {
        endPage = [self pageAtIndex:last - 1];
        end = NSUIntegerMax;
    }
    return [self selectionFromPage:startPage atCharacterIndex:start toPage:endPage atCharacterIndex:end];
}

- (id)delegate
{
    return objc_loadWeak(&_delegate);
}

- (void)setDelegate:(id)delegate
{
    objc_storeWeak(&_delegate, delegate);
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
