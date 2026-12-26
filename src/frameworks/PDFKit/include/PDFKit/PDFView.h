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
#include <Foundation/Foundation.h>

PDFKIT_EXPORT NSNotificationName const PDFViewDocumentChangedNotification;
PDFKIT_EXPORT NSNotificationName const PDFViewPageChangedNotification;
PDFKIT_EXPORT NSNotificationName const PDFViewSelectionChangedNotification;
PDFKIT_EXPORT NSNotificationName const PDFViewAnnotationHitNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFViewAnnotationWillHitNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFViewChangedHistoryNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFViewCopyPermissionNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFViewDisplayBoxChangedNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFViewDisplayModeChangedNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFViewPrintPermissionNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFViewScaleChangedNotification API_AVAILABLE(macos(10.4));
PDFKIT_EXPORT NSNotificationName const PDFViewVisiblePagesChangedNotification;

// How a PDF view lays out the pages of its document.
typedef NS_ENUM(NSInteger, PDFDisplayMode) {
    kPDFDisplaySinglePage = 0,
    kPDFDisplaySinglePageContinuous = 1,
    kPDFDisplayTwoUp = 2,
    kPDFDisplayTwoUpContinuous = 3,
};

@interface PDFView : NSObject

@end
