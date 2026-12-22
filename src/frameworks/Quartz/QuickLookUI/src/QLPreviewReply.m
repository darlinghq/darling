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

#import <QuickLookUI/QLPreviewReply.h>
#import "QLPreviewReplyHost.h"

// probe: P5 (no NSSecureCoding or NSCopying here).
@implementation QLPreviewReplyAttachment {
    NSData *_data;
    UTType *_contentType;
}

- (instancetype)initWithData:(NSData *)data contentType:(UTType *)contentType
{
    if ((self = [super init])) {
        _data = [data retain];
        _contentType = [contentType retain];
    }
    return self;
}

- (void)dealloc
{
    [_data release];
    [_contentType release];
    [super dealloc];
}

- (NSData *)data { return _data; }
- (UTType *)contentType { return _contentType; }

@end

@implementation QLPreviewReply {
    QLPreviewReplyKind _kind;
    CGSize _contentSize;
    BOOL _isBitmap;
    NSURL *_fileURL;
    UTType *_contentType;
    id _block;
    NSStringEncoding _stringEncoding;
    NSDictionary *_attachments;
    NSString *_title;
}

// probe: P2, P3, P4 (copy semantics, bare -init, nil arguments): none of them is checked or special-cased here.
- (instancetype)initWithKind:(QLPreviewReplyKind)kind block:(id)block
{
    if ((self = [super init])) {
        _kind = kind;
        _block = [block copy];
        // probe: P1 (darling-swift overlays/QuickLookUI/PROBES.md). UTF-8 and the empty title are documented; the empty
        // attachments are a GUESS.
        _stringEncoding = NSUTF8StringEncoding;
        _attachments = [@{} retain];
        _title = [@"" retain];
    }
    return self;
}

- (instancetype)initWithContextSize:(CGSize)contextSize
                           isBitmap:(BOOL)isBitmap
                       drawingBlock:(BOOL (^)(CGContextRef, QLPreviewReply *, NSError **))drawingBlock
{
    if ((self = [self initWithKind:QLPreviewReplyKindDrawing block:drawingBlock])) {
        _contentSize = contextSize;
        _isBitmap = isBitmap;
    }
    return self;
}

- (instancetype)initWithFileURL:(NSURL *)fileURL
{
    if ((self = [self initWithKind:QLPreviewReplyKindFile block:nil])) {
        _fileURL = [fileURL copy];
    }
    return self;
}

- (instancetype)initWithDataOfContentType:(UTType *)contentType
                              contentSize:(CGSize)contentSize
                        dataCreationBlock:(NSData *(^)(QLPreviewReply *, NSError **))dataCreationBlock
{
    if ((self = [self initWithKind:QLPreviewReplyKindData block:dataCreationBlock])) {
        _contentType = [contentType retain];
        _contentSize = contentSize;
    }
    return self;
}

- (instancetype)initForPDFWithPageSize:(CGSize)defaultPageSize
                 documentCreationBlock:(PDFDocument *(^)(QLPreviewReply *, NSError **))documentCreationBlock
{
    if ((self = [self initWithKind:QLPreviewReplyKindPDF block:documentCreationBlock])) {
        _contentSize = defaultPageSize;
    }
    return self;
}

- (void)dealloc
{
    [_fileURL release];
    [_contentType release];
    [_block release];
    [_attachments release];
    [_title release];
    [super dealloc];
}

- (NSStringEncoding)stringEncoding { return _stringEncoding; }
- (void)setStringEncoding:(NSStringEncoding)stringEncoding { _stringEncoding = stringEncoding; }

- (NSDictionary *)attachments { return _attachments; }

- (void)setAttachments:(NSDictionary *)attachments
{
    NSDictionary *copy = [attachments copy];
    [_attachments release];
    _attachments = copy;
}

- (NSString *)title { return _title; }

- (void)setTitle:(NSString *)title
{
    NSString *copy = [title copy];
    [_title release];
    _title = copy;
}

- (QLPreviewReplyKind)kind { return _kind; }
- (CGSize)contentSize { return _contentSize; }
- (BOOL)isBitmap { return _isBitmap; }
- (NSURL *)fileURL { return _fileURL; }
- (UTType *)contentType { return _contentType; }

- (BOOL)requireKind:(QLPreviewReplyKind)kind error:(NSError **)error
{
    if (_kind == kind) {
        return YES;
    }
    if (error) {
        *error = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFeatureUnsupportedError userInfo:nil];
    }
    return NO;
}

- (BOOL)drawIntoContext:(CGContextRef)context error:(NSError **)error
{
    if (![self requireKind:QLPreviewReplyKindDrawing error:error]) {
        return NO;
    }
    return ((BOOL (^)(CGContextRef, QLPreviewReply *, NSError **))_block)(context, self, error);
}

- (NSData *)createDataAndReturnError:(NSError **)error
{
    if (![self requireKind:QLPreviewReplyKindData error:error]) {
        return nil;
    }
    return ((NSData *(^)(QLPreviewReply *, NSError **))_block)(self, error);
}

- (PDFDocument *)createDocumentAndReturnError:(NSError **)error
{
    if (![self requireKind:QLPreviewReplyKindPDF error:error]) {
        return nil;
    }
    return ((PDFDocument *(^)(QLPreviewReply *, NSError **))_block)(self, error);
}

@end
