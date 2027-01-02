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
#ifndef UIKIT_UIPRINTING_H
#define UIKIT_UIPRINTING_H

#import <UIKit/UIView.h>
#import <UIKit/UIColor.h>
#import <UIKit/UIFont.h>
#import <UIKit/UIBars.h>
#import <UIKit/NSText.h>

NS_ASSUME_NONNULL_BEGIN

@class UIPrintPageRenderer, UIPrintInteractionController, UIPrinterPickerController, UIViewPrintFormatter;

UIKIT_EXTERN NSString *const UIPrintErrorDomain;

typedef NS_ENUM(NSInteger, UIPrintErrorCode) {
	UIPrintingNotAvailableError = 1,
	UIPrintNoContentError,
	UIPrintUnknownImageFormatError,
	UIPrintJobFailedError,
};

typedef NS_ENUM(NSInteger, UIPrintRenderingQuality) {
	UIPrintRenderingQualityBest,
	UIPrintRenderingQualityResponsive,
};

typedef NS_OPTIONS(NSInteger, UIPrinterJobTypes) {
	UIPrinterJobTypeUnknown = 0,
	UIPrinterJobTypeDocument = 1 << 0,
	UIPrinterJobTypeEnvelope = 1 << 1,
	UIPrinterJobTypeLabel = 1 << 2,
	UIPrinterJobTypePhoto = 1 << 3,
	UIPrinterJobTypeReceipt = 1 << 4,
	UIPrinterJobTypeRoll = 1 << 5,
	UIPrinterJobTypeLargeFormat = 1 << 6,
};

/* No printer here has a cutter, so the delegate is not asked. */
typedef NS_ENUM(NSInteger, UIPrinterCutterBehavior) {
	UIPrinterCutterBehaviorNoCut,
	UIPrinterCutterBehaviorPrinterDefault,
	UIPrinterCutterBehaviorCutAfterEachPage,
	UIPrinterCutterBehaviorCutAfterEachCopy,
	UIPrinterCutterBehaviorCutAfterEachJob,
};

typedef NS_ENUM(NSInteger, UIPrintInfoOutputType) {
	UIPrintInfoOutputGeneral,
	UIPrintInfoOutputPhoto,
	UIPrintInfoOutputGrayscale,
	UIPrintInfoOutputPhotoGrayscale,
};

typedef NS_ENUM(NSInteger, UIPrintInfoOrientation) {
	UIPrintInfoOrientationPortrait,
	UIPrintInfoOrientationLandscape,
};

typedef NS_ENUM(NSInteger, UIPrintInfoDuplex) {
	UIPrintInfoDuplexNone,
	UIPrintInfoDuplexLongEdge,
	UIPrintInfoDuplexShortEdge,
};

@interface UIPrintInfo : NSObject <NSCopying, NSCoding>
+ (UIPrintInfo *)printInfo;
+ (UIPrintInfo *)printInfoWithDictionary:(nullable NSDictionary *)dictionary;
@property (nullable, nonatomic, copy) NSString *printerID;
@property (nonatomic, copy) NSString *jobName;
@property (nonatomic) UIPrintInfoOutputType outputType;
@property (nonatomic) UIPrintInfoOrientation orientation;
@property (nonatomic) UIPrintInfoDuplex duplex;
@property (nonatomic, readonly) NSDictionary *dictionaryRepresentation;
@end

@interface UIPrintPaper : NSObject
+ (UIPrintPaper *)bestPaperForPageSize:(CGSize)contentSize withPapersFromArray:(NSArray<UIPrintPaper *> *)paperList;
@property (readonly) CGSize paperSize;
@property (readonly) CGRect printableRect;
/* The deprecated name of printableRect. */
- (CGRect)printRect;
@end

@interface UIPrintFormatter : NSObject <NSCopying>
@property (nullable, nonatomic, readonly, weak) UIPrintPageRenderer *printPageRenderer;
- (void)removeFromPrintPageRenderer;
@property (nonatomic) CGFloat maximumContentHeight;
@property (nonatomic) CGFloat maximumContentWidth;
@property (nonatomic) UIEdgeInsets contentInsets;
@property (nonatomic) UIEdgeInsets perPageContentInsets;
@property (nonatomic) NSInteger startPage;
@property (nonatomic, readonly) NSInteger pageCount;
- (CGRect)rectForPageAtIndex:(NSInteger)pageIndex;
- (void)drawInRect:(CGRect)rect forPageAtIndex:(NSInteger)pageIndex;
@property (nonatomic, readonly) BOOL requiresMainThread;
@end

@interface UISimpleTextPrintFormatter : UIPrintFormatter
- (instancetype)initWithText:(NSString *)text;
- (instancetype)initWithAttributedText:(NSAttributedString *)attributedText;
@property (nullable, nonatomic, copy) NSString *text;
@property (nullable, nonatomic, copy) NSAttributedString *attributedText;
@property (nullable, nonatomic, strong) UIFont *font;
@property (nullable, nonatomic, strong) UIColor *color;
@property (nonatomic) NSTextAlignment textAlignment;
@end

@interface UIMarkupTextPrintFormatter : UIPrintFormatter
- (instancetype)initWithMarkupText:(NSString *)markupText;
@property (nullable, nonatomic, copy) NSString *markupText;
@end

@interface UIViewPrintFormatter : UIPrintFormatter
@property (nonatomic, readonly) UIView *view;
@end

@interface UIView (UIPrintFormatter)
- (UIViewPrintFormatter *)viewPrintFormatter;
- (void)drawRect:(CGRect)rect forViewPrintFormatter:(UIViewPrintFormatter *)formatter;
@end

@interface UIPrintPageRenderer : NSObject
@property (nonatomic) CGFloat headerHeight;
@property (nonatomic) CGFloat footerHeight;
@property (nonatomic, readonly) CGRect paperRect;
@property (nonatomic, readonly) CGRect printableRect;
@property (nonatomic, readonly) NSInteger numberOfPages;
@property (nullable, atomic, copy) NSArray<UIPrintFormatter *> *printFormatters;
- (nullable NSArray<UIPrintFormatter *> *)printFormattersForPageAtIndex:(NSInteger)pageIndex;
- (void)addPrintFormatter:(UIPrintFormatter *)formatter startingAtPageAtIndex:(NSInteger)pageIndex;
- (void)prepareForDrawingPages:(NSRange)range;
- (UIPrintRenderingQuality)currentRenderingQualityForRequestedRenderingQuality:(UIPrintRenderingQuality)requestedRenderingQuality;
- (void)drawPageAtIndex:(NSInteger)pageIndex inRect:(CGRect)printableRect;
- (void)drawPrintFormatter:(UIPrintFormatter *)printFormatter forPageAtIndex:(NSInteger)pageIndex;
- (void)drawHeaderForPageAtIndex:(NSInteger)pageIndex inRect:(CGRect)headerRect;
- (void)drawContentForPageAtIndex:(NSInteger)pageIndex inRect:(CGRect)contentRect;
- (void)drawFooterForPageAtIndex:(NSInteger)pageIndex inRect:(CGRect)footerRect;
@end

@interface UIPrinter : NSObject
+ (UIPrinter *)printerWithURL:(NSURL *)url;
@property (readonly) NSURL *URL;
@property (readonly) NSString *displayName;
@property (nullable, readonly) NSString *displayLocation;
@property (nullable, readonly) NSString *makeAndModel;
@property (readonly) UIPrinterJobTypes supportedJobTypes;
@property (readonly) BOOL supportsColor;
@property (readonly) BOOL supportsDuplex;
@property (readonly) NSSet<NSString *> *supportedContentTypes;
- (void)contactPrinter:(void (^)(BOOL available))completionHandler;
@end

@protocol UIPrintInteractionControllerDelegate <NSObject>
@optional
- (UIPrintPaper *)printInteractionController:(UIPrintInteractionController *)printInteractionController choosePaper:(NSArray<UIPrintPaper *> *)paperList;
- (void)printInteractionControllerWillPresentPrinterOptions:(UIPrintInteractionController *)printInteractionController;
- (void)printInteractionControllerDidPresentPrinterOptions:(UIPrintInteractionController *)printInteractionController;
- (void)printInteractionControllerWillDismissPrinterOptions:(UIPrintInteractionController *)printInteractionController;
- (void)printInteractionControllerDidDismissPrinterOptions:(UIPrintInteractionController *)printInteractionController;
- (void)printInteractionControllerWillStartJob:(UIPrintInteractionController *)printInteractionController;
- (void)printInteractionControllerDidFinishJob:(UIPrintInteractionController *)printInteractionController;
- (UIPrinterCutterBehavior)printInteractionController:(UIPrintInteractionController *)printInteractionController chooseCutterBehavior:(NSArray *)availableBehaviors;
@end

typedef void (^UIPrintInteractionCompletionHandler)(UIPrintInteractionController *printInteractionController, BOOL completed, NSError * _Nullable error);

@interface UIPrintInteractionController : NSObject
@property (class, nonatomic, readonly, getter=isPrintingAvailable) BOOL printingAvailable;
@property (class, nonatomic, readonly) NSSet<NSString *> *printableUTIs;
+ (BOOL)canPrintURL:(NSURL *)url;
+ (BOOL)canPrintData:(NSData *)data;
+ (UIPrintInteractionController *)sharedPrintController;
@property (nullable, nonatomic, strong) UIPrintInfo *printInfo;
@property (nullable, nonatomic, weak) id<UIPrintInteractionControllerDelegate> delegate;
@property (nonatomic) BOOL showsPageRange;
@property (nonatomic) BOOL showsNumberOfCopies;
@property (nonatomic) BOOL showsPaperSelectionForLoadedPapers;
/* The print panel always offers the orientation; the value is kept. */
@property (nonatomic) BOOL showsPaperOrientation;
@property (nullable, nonatomic, readonly) UIPrintPaper *printPaper;
@property (nullable, nonatomic, strong) UIPrintPageRenderer *printPageRenderer;
@property (nullable, nonatomic, strong) UIPrintFormatter *printFormatter;
@property (nullable, nonatomic, copy) id printingItem;
@property (nullable, nonatomic, copy) NSArray *printingItems;
- (BOOL)presentAnimated:(BOOL)animated completionHandler:(nullable UIPrintInteractionCompletionHandler)completion;
- (BOOL)presentFromRect:(CGRect)rect inView:(UIView *)view animated:(BOOL)animated completionHandler:(nullable UIPrintInteractionCompletionHandler)completion;
- (BOOL)presentFromBarButtonItem:(UIBarButtonItem *)item animated:(BOOL)animated completionHandler:(nullable UIPrintInteractionCompletionHandler)completion;
- (BOOL)printToPrinter:(UIPrinter *)printer completionHandler:(nullable UIPrintInteractionCompletionHandler)completion;
- (void)dismissAnimated:(BOOL)animated;
@end

typedef void (^UIPrinterPickerCompletionHandler)(UIPrinterPickerController *printerPickerController, BOOL userDidSelect, NSError * _Nullable error);

@protocol UIPrinterPickerControllerDelegate <NSObject>
@optional
- (void)printerPickerControllerWillPresent:(UIPrinterPickerController *)printerPickerController;
- (void)printerPickerControllerDidDismiss:(UIPrinterPickerController *)printerPickerController;
- (void)printerPickerControllerDidSelectPrinter:(UIPrinterPickerController *)printerPickerController;
@end

@interface UIPrinterPickerController : NSObject
+ (UIPrinterPickerController *)printerPickerControllerWithInitiallySelectedPrinter:(nullable UIPrinter *)printer;
@property (nullable, nonatomic, readonly) UIPrinter *selectedPrinter;
@property (nullable, nonatomic, weak) id<UIPrinterPickerControllerDelegate> delegate;
- (BOOL)presentAnimated:(BOOL)animated completionHandler:(nullable UIPrinterPickerCompletionHandler)completion;
- (BOOL)presentFromRect:(CGRect)rect inView:(UIView *)view animated:(BOOL)animated completionHandler:(nullable UIPrinterPickerCompletionHandler)completion;
- (BOOL)presentFromBarButtonItem:(UIBarButtonItem *)item animated:(BOOL)animated completionHandler:(nullable UIPrinterPickerCompletionHandler)completion;
- (void)dismissAnimated:(BOOL)animated;
@end

/* A printer offered by a print service extension.  Darling hosts no
 * extensions, so these are only the application's own values. */
@interface UIPrinterDestination : NSObject <NSSecureCoding>
- (instancetype)initWithURL:(NSURL *)url;
@property (readwrite, copy) NSURL *URL;
@property (readwrite, copy, nullable) NSString *displayName;
@property (readwrite, copy, nullable) NSData *txtRecord;
@end

@interface UIPrintServiceExtension : NSObject
- (NSArray<UIPrinterDestination *> *)printerDestinationsForPrintInfo:(UIPrintInfo *)printInfo;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIPRINTING_H */
