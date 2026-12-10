/* SPDX-License-Identifier: GPL-3.0-only */
/* The International Utilities Package of a classic application (_Pack6, 0xA9ED; the selector is the word on top of the stack): the
   date and time strings, the numeric-format resource, and the international resources.

   Inside Macintosh: Text, Chapter 5 "Text Utilities" (DateString, TimeString, LongDateString, LongTimeString), Chapter 6 "Script Manager"
   (GetIntlResource, GetIntlResourceTable, ClearIntlResourceCache), Appendix B "International Resources" ('itl0', 'itl1', 'itl2', 'itl4')
   and Appendix D "Renamed and Relocated Text Routines", which gives the name each Pack6 routine has now; Multiversal IntlUtil.yaml (MIT)
   for the selectors and signatures.

   - The strings are the ones the book's examples show for the U.S. resources, built from the fields of the 'itl0' (short dates, times) and
     'itl1' (long dates) resource of the handle the program passes, or of the one GetIntlResource finds when it passes NIL. Darling has one
     script system, Roman, so the resource is the 'itlN' 0 of the resource chain (the System resources, ClassicSystem.rsrc, or the
     program's own). A call that cannot read its resource gives an empty string: a Pascal procedure has no way to say more.
   - The comparisons and orders (IUMagString and the rest) are Darling's CarbonCore functions, which trap-status.tsv calls directly; only
     the ones that need a default argument are here.
   - Handles are Darling's (host pointers) in a 32-bit application and the zone's (classic_zone.h) in a 24-bit one, whose master pointers
     carry flag bytes: the functions tell which by the installed heap (classic_mem.h).

   What the books leave open is recorded in GUESS.tsv as IU1 to IU7. */
#ifndef CLASSIC_PACK6_H
#define CLASSIC_PACK6_H

#include <stdint.h>

/* IUDateString(date, form, *result) and IUDatePString(date, form, *result, itlHandle): date is seconds since 1 January 1904, form shortDate
   (0), longDate (1) or abbrevDate (2); the handle is the 'itl0' (short) or 'itl1' (long and abbreviated), NIL for the current script's */
void classic_IUDateString(int32_t date, int8_t form, void *result);
void classic_IUDatePString(int32_t date, int8_t form, void *result, void *itl);
/* IUTimeString(date, wantSeconds, *result) and IUTimePString(date, wantSeconds, *result, itl0Handle) */
void classic_IUTimeString(int32_t date, uint8_t seconds, void *result);
void classic_IUTimePString(int32_t date, uint8_t seconds, void *result, void *itl);
/* IULDateString(*dateTime, form, *result, itlHandle) and IULTimeString(*dateTime, wantSeconds, *result, itl0Handle): the date is a
   LongDateTime, 8 bytes in guest byte order, seconds since 1 January 1904 (signed) */
void classic_IULDateString(void *date_time, int8_t form, void *result, void *itl);
void classic_IULTimeString(void *date_time, uint8_t seconds, void *result, void *itl);
/* IsMetric: the metricSys byte of the current 'itl0' */
uint8_t classic_IsMetric(void);

/* GetIntlResource(theID) for theID 0, 1, 2, 4, 5 ('itl0', 'itl1', 'itl2', 'itl4', 'itl5'); NIL for any other */
void *classic_GetIntlResource(int16_t id);
/* GetIntlResourceTable(script, tableCode, *itlHandle, *offset, *length): the handle (a guest address), offset and length of a word-break or
   token table; a NIL handle and 0 where the script or table is not there. offset and length are 4-byte results in guest byte order */
void classic_GetIntlResourceTable(int16_t script, int16_t table_code, void *itl_handle, void *offset, void *length);
/* ClearIntlResourceCache: Darling keeps no cache of the resource IDs, so there is nothing to clear */
void classic_ClearIntlResourceCache(void);

/* IUMagString(aPtr, bPtr, aLen, bLen), IUMagPString(.., itl2Handle) and IUMagIDString: CompareText and IdenticalText of CarbonCore on Mac Roman
   text, with no itl2 resource (script 0, language 0) */
int16_t classic_IUMagString(void *a, void *b, int16_t a_len, int16_t b_len);
int16_t classic_IUMagPString(void *a, void *b, int16_t a_len, int16_t b_len, void *itl2);
int16_t classic_IUMagIDString(void *a, void *b, int16_t a_len, int16_t b_len);

#endif
