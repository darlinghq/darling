/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Printing Manager of a classic application (Inside Macintosh volume II "The Printing Manager", Imaging With QuickDraw "Printing":
   PrOpen, PrClose, PrintDefault, PrValidate, PrStlDialog, PrJobDialog, PrJobMerge, PrOpenDoc, PrOpenPage, PrClosePage, PrCloseDoc,
   PrPicFile, PrError, PrSetError, PrDrvrOpen, PrDrvrClose, PrDrvrDCE, PrDrvrVers, PrCtlCall,
   PrGeneral, PrStlInit, PrJobInit, PrDlgMain), the routines of the trap _PrGlue ($A8FD, the selector a long on top of the
   stack). The TPrint record of the books (120 bytes, THPrint a handle to it) is the application's; this layer keeps it in step with
   a print session of PrintCore (the Carbon Printing Manager: a page format, print settings, a session) and turns the pages the
   application draws into the printing port into pages of that session's document.

   - The page format and the print settings are built from the record at each call (the paper size in prStl.iPageV and iPageH, in
     120ths of an inch, the orientation and the scale in the record's private printX words), so a copied or saved record keeps
     its meaning; the print settings that the Job dialog accepted (the destination of the document) are kept by this layer.
   - The printing port (TPrPort, 178 bytes) is a GrafPort of the classic QuickDraw over a 1-bit image of the page rectangle at
     72 dpi. PrClosePage hands the image to the document's current page as a Core Graphics image, scaled to the page rectangle
     of the page format. There is no spool file: pages are imaged as they are drawn, whether the job is a draft loop or a
     spool loop, and PrPicFile finds nothing left to print.
   - The dialogs are PrintCore's page setup and print dialogs (Carbon's Print framework): the record gets their results.
   - PrStlInit, PrJobInit and PrDlgMain use dialogs of the Dialog Manager instead, whose TPrDlg the program gets as the DialogPtr, so that
     it can add items and set pItemProc and pFltrProc. Their items: OK and Cancel (1 and 2), then orientation and scale, or copies and pages.
   - PrError is the low-memory word PrintErr. With no printer driver, PrDrvrDCE answers NIL, PrCtlCall accepts device control and refuses
     output, and PrGeneral knows the one resolution of the pages (72 dpi).
   The rows are the classic layer's own (trap-status.tsv, fn=classic_pr_*). */
#ifndef CLASSIC_PRINT_H
#define CLASSIC_PRINT_H

#include <stdint.h>

/* The host address of the low-memory block (PrintErr is in it) */
void classic_print_bind(uint8_t *lowmem);

void classic_pr_Open(void);
void classic_pr_Close(void);
int16_t classic_pr_Error(void);
void classic_pr_SetError(int16_t err);
void classic_pr_DrvrOpen(void);
void classic_pr_DrvrClose(void);
/* THPrint hPrint: a handle to the 120-byte TPrint */
void classic_pr_PrintDefault(void *hPrint);
uint8_t classic_pr_Validate(void *hPrint);
uint8_t classic_pr_StlDialog(void *hPrint);
uint8_t classic_pr_JobDialog(void *hPrint);
void classic_pr_JobMerge(void *hSrc, void *hDst);
/* port is the TPrPort the application provides, or NIL to have one made; the result is the printing port (NIL with PrintErr set when
   the document could not be started) */
void *classic_pr_OpenDoc(void *hPrint, void *port, void *io_buf);
void classic_pr_OpenPage(void *port, void *page_frame);
void classic_pr_ClosePage(void *port);
void classic_pr_CloseDoc(void *port);
void classic_pr_PicFile(void *hPrint, void *port, void *io_buf, void *dev_buf, void *status);

/* PrGeneral: pData is a TGnlData (or the record that extends it) */
void classic_pr_General(void *data);
int16_t classic_pr_DrvrVers(void);
void *classic_pr_DrvrDCE(void);
void classic_pr_CtlCall(int16_t which, int32_t param1, int32_t param2, int32_t param3);
/* The results are TPPrDlg; init is the 68K address of the initialization function */
void *classic_pr_StlInit(void *hPrint);
void *classic_pr_JobInit(void *hPrint);
uint8_t classic_pr_DlgMain(void *hPrint, uint32_t init);

/* The page image of a printing port: its pixels, the row size and the page rectangle (top, left, bottom, right), or NULL for a port
   that is not open. For the host test, which has no QuickDraw to draw with. */
uint8_t *classic_pr_page_image(void *port, uint16_t *row_bytes, int16_t rect[4]);

#endif
