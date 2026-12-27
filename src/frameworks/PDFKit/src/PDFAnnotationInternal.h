// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// What PDFKit itself makes annotations of.

#import <PDFKit/PDFBorder.h>

@interface PDFBorder (PDFKitInternal)
- (instancetype)_initWithLineWidth:(CGFloat)lineWidth style:(PDFBorderStyle)style
                       dashPattern:(nullable NSArray *)dashPattern;
@end
