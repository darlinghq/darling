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

static void loadInfoKeywords(CGPDFDictionaryRef info, NSMutableDictionary *dest)
{
    CGPDFStringRef pdfStr = NULL;
    if (!CGPDFDictionaryGetString(info, "Keywords", &pdfStr) || pdfStr == NULL)
        return;
    CFStringRef raw = CGPDFStringCopyTextString(pdfStr);
    if (raw == NULL)
        return;
    NSCharacterSet *seps = [NSCharacterSet characterSetWithCharactersInString:@",;"];
    NSCharacterSet *ws = [NSCharacterSet whitespaceAndNewlineCharacterSet];
    NSArray *parts = [(NSString *)raw componentsSeparatedByCharactersInSet:seps];
    NSMutableArray *keywords = [[NSMutableArray alloc] initWithCapacity:[parts count]];
    for (NSString *part in parts) {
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
    [_pageTexts release];
    CGPDFDocumentRelease(_documentRef);
    [super dealloc];
}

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

// Observed on macOS 10.14.4: a document without /Info (also one made with -init) has an
// empty dictionary, a locked one nil, and setting nil leaves the file's own attributes.
- (NSDictionary *)documentAttributes
{
    if ([self isLocked])
        return nil;
    @synchronized (_reader) {
        if (!_attributesLoaded) {
            _attributesLoaded = YES;
            NSMutableDictionary *dict = [[NSMutableDictionary alloc] init];
            CGPDFDictionaryRef info = (_documentRef != NULL) ? CGPDFDocumentGetInfo(_documentRef) : NULL;
            if (info != NULL) {
                loadInfoString(info, "Title", PDFDocumentTitleAttribute, dict);
                loadInfoString(info, "Author", PDFDocumentAuthorAttribute, dict);
                loadInfoString(info, "Subject", PDFDocumentSubjectAttribute, dict);
                loadInfoString(info, "Creator", PDFDocumentCreatorAttribute, dict);
                loadInfoString(info, "Producer", PDFDocumentProducerAttribute, dict);
                loadInfoKeywords(info, dict);
                loadInfoDate(info, "CreationDate", PDFDocumentCreationDateAttribute, dict);
                loadInfoDate(info, "ModDate", PDFDocumentModificationDateAttribute, dict);
            }
            _attributes = dict;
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
        if (CGPDFDocumentIsUnlocked(_documentRef))
            return YES;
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
        return (_documentRef != NULL) && CGPDFDocumentAllowsPrinting(_documentRef);
    }
}

- (BOOL)allowsCopying
{
    @synchronized (_reader) {
        return (_documentRef != NULL) && CGPDFDocumentAllowsCopying(_documentRef);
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
