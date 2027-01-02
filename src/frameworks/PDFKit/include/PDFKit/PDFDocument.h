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

#import <PDFKit/PDFKitExport.h>
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

@class PDFDocumentReader, PDFOutline, PDFPage, PDFSelection;

typedef NSString *PDFDocumentAttribute;
typedef NSString *PDFDocumentWriteOption;

PDFKIT_EXPORT PDFDocumentAttribute const PDFDocumentAuthorAttribute;
PDFKIT_EXPORT PDFDocumentAttribute const PDFDocumentCreationDateAttribute;
PDFKIT_EXPORT PDFDocumentAttribute const PDFDocumentCreatorAttribute;
PDFKIT_EXPORT PDFDocumentAttribute const PDFDocumentKeywordsAttribute;
PDFKIT_EXPORT PDFDocumentAttribute const PDFDocumentModificationDateAttribute;
PDFKIT_EXPORT PDFDocumentAttribute const PDFDocumentSubjectAttribute;
PDFKIT_EXPORT PDFDocumentAttribute const PDFDocumentTitleAttribute;

PDFKIT_EXPORT PDFDocumentWriteOption const PDFDocumentBurnInAnnotationsOption;
PDFKIT_EXPORT PDFDocumentWriteOption const PDFDocumentOptimizeImagesForScreenOption;
PDFKIT_EXPORT PDFDocumentWriteOption const PDFDocumentSaveImagesAsJPEGOption;
PDFKIT_EXPORT PDFDocumentWriteOption const PDFDocumentSaveTextFromOCROption;

PDFKIT_EXPORT NSNotificationName const PDFDocumentDidBeginFindNotification;
PDFKIT_EXPORT NSNotificationName const PDFDocumentDidBeginPageFindNotification;
PDFKIT_EXPORT NSNotificationName const PDFDocumentDidEndFindNotification;
PDFKIT_EXPORT NSNotificationName const PDFDocumentDidEndPageFindNotification;
PDFKIT_EXPORT NSNotificationName const PDFDocumentDidUnlockNotification;
PDFKIT_EXPORT PDFDocumentWriteOption const PDFDocumentAccessPermissionsOption API_AVAILABLE(macos(12.0));
PDFKIT_EXPORT NSNotificationName const PDFDocumentDidBeginPageWriteNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFDocumentDidBeginWriteNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFDocumentDidEndPageWriteNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFDocumentDidEndWriteNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFDocumentDidFindMatchNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSString * const PDFDocumentFoundSelectionKey API_AVAILABLE(macos(11.1));
PDFKIT_EXPORT PDFDocumentWriteOption const PDFDocumentOwnerPasswordOption API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSString * const PDFDocumentPageIndexKey API_AVAILABLE(macos(11.1));
PDFKIT_EXPORT PDFDocumentAttribute const PDFDocumentProducerAttribute API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT PDFDocumentWriteOption const PDFDocumentUserPasswordOption API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT PDFDocumentWriteOption const kPDFDocumentWriteOption_UseAppendMode;

NS_ASSUME_NONNULL_BEGIN

// None while locked, User once opened without the owner password (macOS 26.7.3, runs 53087713482 and 53088073816).
typedef NS_ENUM(NSInteger, PDFDocumentPermissions) {
    kPDFDocumentPermissionsNone = 0,
    kPDFDocumentPermissionsUser = 1,
    kPDFDocumentPermissionsOwner = 2
};

// The values are those of CGPDFAccessPermissions, measured on macOS 26.7.3 (run 53087713482).
typedef NS_OPTIONS(NSUInteger, PDFAccessPermissions) {
    PDFAllowsLowQualityPrinting = 1 << 0,
    PDFAllowsHighQualityPrinting = 1 << 1,
    PDFAllowsDocumentChanges = 1 << 2,
    PDFAllowsDocumentAssembly = 1 << 3,
    PDFAllowsContentCopying = 1 << 4,
    PDFAllowsContentAccessibility = 1 << 5,
    PDFAllowsCommenting = 1 << 6,
    PDFAllowsFormFieldEntry = 1 << 7,
};

// What a search started with beginFindString: tells the delegate of its document.
@protocol PDFDocumentDelegate <NSObject>
@optional
- (void)documentDidBeginDocumentFind:(NSNotification *)notification;
- (void)documentDidEndDocumentFind:(NSNotification *)notification;
- (void)documentDidBeginPageFind:(NSNotification *)notification;
- (void)documentDidEndPageFind:(NSNotification *)notification;
- (void)documentDidFindMatch:(NSNotification *)notification;
- (void)didMatchString:(PDFSelection *)instance;
@end

@interface PDFDocument : NSObject
{
@private
    CGPDFDocumentRef _Nullable _documentRef;
    NSURL * _Nullable _documentURL;
    NSMutableArray * _Nullable _pages;
    NSMutableDictionary * _Nullable _attributes;
    BOOL _attributesLoaded;
    id _Nullable _delegate; // weak reference, see PDFDocument.m
    PDFDocumentReader * _Nullable _reader;
}

- (instancetype)init;
- (nullable instancetype)initWithURL:(NSURL *)url;
- (nullable instancetype)initWithData:(NSData *)data;

@property (nonatomic, readonly, nullable) NSURL *documentURL;
@property (nonatomic, readonly, nullable) CGPDFDocumentRef documentRef;
@property (nonatomic, copy, nullable) NSDictionary *documentAttributes;
@property (nonatomic, readonly) NSInteger majorVersion;
@property (nonatomic, readonly) NSInteger minorVersion;
@property (nonatomic, readonly) BOOL isEncrypted;
@property (nonatomic, readonly) BOOL isLocked;
- (BOOL)unlockWithPassword:(NSString *)password;
@property (nonatomic, readonly) BOOL allowsPrinting;
@property (nonatomic, readonly) BOOL allowsCopying;
@property (nonatomic, readonly) PDFDocumentPermissions permissionsStatus;
@property (nonatomic, readonly) PDFAccessPermissions accessPermissions;
@property (nonatomic, readonly) BOOL allowsDocumentChanges;
@property (nonatomic, readonly) BOOL allowsDocumentAssembly;
@property (nonatomic, readonly) BOOL allowsContentAccessibility;
@property (nonatomic, readonly) BOOL allowsCommenting;
@property (nonatomic, readonly) BOOL allowsFormFieldEntry;
@property (nonatomic, readonly) NSUInteger pageCount;
@property (nonatomic, readonly) Class pageClass;
- (nullable PDFPage *)pageAtIndex:(NSUInteger)index;
- (NSUInteger)indexForPage:(PDFPage *)page;

// The text of all pages, joined by line feeds; nil for a locked document.
@property (nonatomic, readonly, nullable) NSString *string;
@property (nonatomic, readonly, nullable) PDFSelection *selectionForEntireDocument;
// A match is within one page: one that crosses a page break is not found.
- (NSArray<PDFSelection *> *)findString:(NSString *)string withOptions:(NSStringCompareOptions)options;
- (nullable PDFSelection *)findString:(NSString *)string
                        fromSelection:(nullable PDFSelection *)selection
                          withOptions:(NSStringCompareOptions)options;
- (nullable PDFSelection *)selectionFromPage:(PDFPage *)startPage atPoint:(CGPoint)startPoint
                                      toPage:(PDFPage *)endPage atPoint:(CGPoint)endPoint;
- (nullable PDFSelection *)selectionFromPage:(PDFPage *)startPage atCharacterIndex:(NSUInteger)startCharacter
                                      toPage:(PDFPage *)endPage atCharacterIndex:(NSUInteger)endCharacter;
// Weak reference in PDFKit's interface; clears to nil when the delegate is deallocated.
@property (nonatomic, assign, nullable) id delegate;

@end

@interface PDFDocument (Writing)
// The opened file with what was added since, as an incremental update: text markups on the file's pages can be saved.
// nil or NO, with the reason logged, for every other change; the file is then left as it is.
- (nullable NSData *)dataRepresentation;
- (nullable NSData *)dataRepresentationWithOptions:(nullable NSDictionary *)options;
- (BOOL)writeToURL:(NSURL *)url;
- (BOOL)writeToURL:(NSURL *)url withOptions:(nullable NSDictionary<PDFDocumentWriteOption, id> *)options;
- (BOOL)writeToFile:(NSString *)path;
- (BOOL)writeToFile:(NSString *)path withOptions:(nullable NSDictionary<PDFDocumentWriteOption, id> *)options;
@end

@interface PDFDocument (Find)
// Searches a page at a time on the main queue, and keeps the document until it is over. A new
// search cancels the one under way.
- (void)beginFindString:(NSString *)string withOptions:(NSStringCompareOptions)options;
- (void)beginFindStrings:(NSArray<NSString *> *)strings withOptions:(NSStringCompareOptions)options;
- (void)cancelFindString;
@property (nonatomic, readonly) BOOL isFinding;
@end

// In a category, so that no storage is synthesized; see PDFDocumentOutline.m.
@interface PDFDocument (Outline)
// The root of the table of contents, read from the file; nil without one and while locked.
// outlineItemForSelection: is missing: it needs the text of the pages.
@property (nonatomic, retain, nullable) PDFOutline *outlineRoot;
@end

NS_ASSUME_NONNULL_END

// Private, called by Preview. Test: tests/src/pdfkit_view_preview.m
@interface PDFDocument (PreviewPrivate)
- (NSIndexSet *)bookmarkedPages;
// GUESS: the return type and both argument types; only the selector is known.
- (BOOL)checkForPermissions:(NSUInteger)permissions windowForSheet:(nullable id)window;
@end
