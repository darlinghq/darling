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
/* Printing for UIKit, run through AppKit. */
#ifndef UIKITMACHELPER_UIMHPRINTING_H
#define UIKITMACHELPER_UIMHPRINTING_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

NS_ASSUME_NONNULL_BEGIN

/* Paper in points. */
typedef struct {
	CGSize size;
	CGRect printableRect;
} UIMHPaper;

@interface UIMHPrintSettings : NSObject
@property (nonatomic, copy, nullable) NSString *jobName;
@property (nonatomic) BOOL landscape;
@property (nonatomic) BOOL grayscale;
@property (nonatomic) NSInteger copies;
@property (nonatomic) BOOL showsPanel;
@property (nonatomic, copy, nullable) NSString *printerName;
@end

/* The pages of a print job.  Drawing contexts have the origin at the top-left
 * of the paper, in points. */
@protocol UIMHPrintSource <NSObject>
/* Called once per job, before the first page. */
- (NSInteger)numberOfPagesForPaper:(UIMHPaper)paper;
- (void)drawPageAtIndex:(NSInteger)index paper:(UIMHPaper)paper context:(CGContextRef)context;
@end

@interface UIMHPrinting : NSObject
/* The default paper of the default printer. */
+ (UIMHPaper)defaultPaperForLandscape:(BOOL)landscape;
+ (NSArray<NSString *> *)printerNames;
/* Runs a print job.  completed is NO when the user cancels or it fails. */
+ (void)printSource:(id<UIMHPrintSource>)source
           settings:(UIMHPrintSettings *)settings
         completion:(void (^)(BOOL completed))completion;
@end

NS_ASSUME_NONNULL_END

#endif
