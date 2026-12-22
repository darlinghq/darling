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

#ifndef _QUICKLOOKUI_QLPREVIEWREPLY_H_
#define _QUICKLOOKUI_QLPREVIEWREPLY_H_

#import <Foundation/Foundation.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <CoreGraphics/CoreGraphics.h>

// The macOS header imports all of <PDFKit/PDFKit.h>; Darling's umbrella header is not a clean module, so only the
// document class, which the PDF initializer uses, is imported.
#import <PDFKit/PDFDocument.h>

NS_ASSUME_NONNULL_BEGIN

/// An attachment of an HTML preview: data that the HTML refers to as cid:<identifier>.
API_AVAILABLE(ios(15.0), macos(12.0)) API_UNAVAILABLE(watchos,tvos) __attribute__((visibility("default")))
@interface QLPreviewReplyAttachment : NSObject

@property (readonly) NSData *data;
@property (readonly) UTType *contentType;

- (instancetype)initWithData:(NSData *)data contentType:(UTType *)contentType;

@end

/// The answer of a data-based preview provider: a drawing, a file, data of a supported type or a PDF document.
API_AVAILABLE(ios(15.0), macos(12.0)) API_UNAVAILABLE(watchos,tvos) __attribute__((visibility("default")))
@interface QLPreviewReply : NSObject

/// The encoding of text and HTML previews. NSUTF8StringEncoding until set.
@property NSStringEncoding stringEncoding;

/// The attachments of an HTML preview, keyed by the identifier that the HTML names after cid:.
@property (copy) NSDictionary<NSString *, QLPreviewReplyAttachment *> *attachments;

/// The title of the preview. The empty string asks for the file name.
@property (copy) NSString *title;

/// The preview is drawn into a bitmap or vector context of contextSize by drawingBlock. The block gets this reply too
/// and returns YES, or NO with the error set.
- (instancetype)initWithContextSize:(CGSize)contextSize
                           isBitmap:(BOOL)isBitmap
                       drawingBlock:(BOOL (^)(CGContextRef context, QLPreviewReply *reply, NSError **error))drawingBlock;

/// The preview is the file at fileURL (an image, PDF, HTML, XML, plain text, RTF, RTFD, movie or audio file).
- (instancetype)initWithFileURL:(NSURL *)fileURL;

/// The preview is the data that dataCreationBlock returns, of contentType; contentSize is the size to show it at
/// while it is made. The block returns nil with the error set when it fails.
- (instancetype)initWithDataOfContentType:(UTType *)contentType
                              contentSize:(CGSize)contentSize
                        dataCreationBlock:(NSData * _Nullable (^)(QLPreviewReply *reply, NSError **error))dataCreationBlock;

@end

@interface QLPreviewReply (UI)

/// The preview is the PDF document that documentCreationBlock returns; defaultPageSize is the size of its first page.
- (instancetype)initForPDFWithPageSize:(CGSize)defaultPageSize
                 documentCreationBlock:(PDFDocument * _Nullable (^)(QLPreviewReply *reply, NSError **error))documentCreationBlock;

@end

/// How a QLPreviewReply was made. Darling only: the part of the Quick Look host that consumes a reply reads this and
/// runs the block; none of it is in the macOS header.
typedef NS_ENUM(NSInteger, QLPreviewReplyKind) {
    QLPreviewReplyKindDrawing,
    QLPreviewReplyKindFile,
    QLPreviewReplyKindData,
    QLPreviewReplyKindPDF,
};

@interface QLPreviewReply (DarlingHost)

@property (readonly) QLPreviewReplyKind kind;
/// The context size of a drawing, the content size of data or the page size of a PDF; CGSizeZero for a file.
@property (readonly) CGSize contentSize;
@property (readonly) BOOL isBitmap;
@property (readonly, nullable) NSURL *fileURL;
@property (readonly, nullable) UTType *contentType;

/// Runs the block of the kind. They fail with NSCocoaErrorDomain NSFeatureUnsupportedError when the reply is of
/// another kind, and with the block's own error otherwise.
- (BOOL)drawIntoContext:(CGContextRef)context error:(NSError **)error;
- (nullable NSData *)createDataAndReturnError:(NSError **)error;
- (nullable PDFDocument *)createDocumentAndReturnError:(NSError **)error;

@end

NS_ASSUME_NONNULL_END

#endif
