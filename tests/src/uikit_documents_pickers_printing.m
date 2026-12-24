// Copyright (C) 2026 Lubos Dolezel
//
// PDF rendering, print formatters and the page renderer (no window server needed for the model).
#import <UIKit/UIKit.h>
#include <stdio.h>

static int failures;
static void expect(BOOL condition, const char *what)
{
    printf("%s: %s\n", condition ? "PASS" : "FAIL", what);
    if (!condition)
        failures++;
}

static int pages(NSData *data)
{
    CGDataProviderRef provider = CGDataProviderCreateWithCFData((__bridge CFDataRef)data);
    CGPDFDocumentRef document = CGPDFDocumentCreateWithProvider(provider);
    CGDataProviderRelease(provider);
    int count = document ? (int)CGPDFDocumentGetNumberOfPages(document) : -1;
    CGPDFDocumentRelease(document);
    return count;
}

int main(void)
{
    @autoreleasepool {
        UIGraphicsPDFRenderer *renderer = [[UIGraphicsPDFRenderer alloc] initWithBounds:CGRectMake(0, 0, 200, 300)];
        NSData *data = [renderer PDFDataWithActions:^(UIGraphicsPDFRendererContext *context) {
            [context beginPage];
            expect(CGRectEqualToRect(context.pdfContextBounds, CGRectMake(0, 0, 200, 300)), "page bounds");
            expect(UIGraphicsGetCurrentContext() == context.CGContext, "the PDF context is current");
            [context beginPage];
        }];
        expect(pages(data) == 2, "the renderer wrote two pages");

        NSMutableData *functions = [NSMutableData data];
        UIGraphicsBeginPDFContextToData(functions, CGRectZero, nil);
        UIGraphicsBeginPDFPage();
        expect(CGRectEqualToRect(UIGraphicsGetPDFContextBounds(), CGRectMake(0, 0, 612, 792)), "the default page is US Letter");
        UIGraphicsEndPDFContext();
        expect(pages(functions) == 1, "the functions wrote one page");

        NSMutableString *text = [NSMutableString string];
        for (int i = 0; i < 200; i++)
            [text appendFormat:@"line %d\n", i];
        UIPrintPageRenderer *pageRenderer = [[UIPrintPageRenderer alloc] init];
        [pageRenderer setValue:[NSValue value:&(CGRect){{0, 0}, {612, 792}} withObjCType:@encode(CGRect)] forKey:@"paperRect"];
        [pageRenderer setValue:[NSValue value:&(CGRect){{36, 36}, {540, 720}} withObjCType:@encode(CGRect)] forKey:@"printableRect"];
        UISimpleTextPrintFormatter *formatter = [[UISimpleTextPrintFormatter alloc] initWithText:text];
        [pageRenderer addPrintFormatter:formatter startingAtPageAtIndex:1];
        expect(formatter.pageCount > 1, "long text takes several pages");
        expect(pageRenderer.numberOfPages == 1 + formatter.pageCount, "pages count from the start page");
        expect([pageRenderer printFormattersForPageAtIndex:0] == nil, "nothing on the page before the start page");
        expect(CGRectEqualToRect([formatter rectForPageAtIndex:1], CGRectMake(36, 36, 540, 720)), "the content rectangle");

        UIMarkupTextPrintFormatter *markup = [[UIMarkupTextPrintFormatter alloc]
            initWithMarkupText:@"<html><body><p>Hello &amp; goodbye</p></body></html>"];
        [pageRenderer setPrintFormatters:nil];
        [pageRenderer addPrintFormatter:markup startingAtPageAtIndex:0];
        expect(pageRenderer.numberOfPages == 1, "short markup takes one page");

        UIPrintInfo *info = [UIPrintInfo printInfo];
        info.jobName = @"job";
        info.orientation = UIPrintInfoOrientationLandscape;
        UIPrintInfo *copy = [UIPrintInfo printInfoWithDictionary:info.dictionaryRepresentation];
        expect([copy.jobName isEqualToString:@"job"] && copy.orientation == UIPrintInfoOrientationLandscape,
               "print info survives its dictionary");
        expect([UIPrintInteractionController canPrintData:data], "PDF data is printable");
        expect(![UIPrintInteractionController canPrintData:[NSData data]], "empty data is not printable");
    }
    return failures != 0;
}
