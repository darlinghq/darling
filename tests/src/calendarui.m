// CFLAGS: -Isrc/private-frameworks/CalendarUI/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework CalendarUI -framework AppKit -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for CalendarUI.framework (MRC). */

#if !defined(__LP64__)
#error "calendarui.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <CalendarUI/CalendarUI.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "calendarui.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/CalendarUI.framework/Versions/A/CalendarUI";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_OBJC_CLASS_$_AllDayContentView", "_OBJC_CLASS_$_CALSoundFile", "_OBJC_CLASS_$_CALSoundFileManager", "_OBJC_CLASS_$_CachedMenuElement",
	"_OBJC_CLASS_$_CalMenuItem", "_OBJC_CLASS_$_CalUIAXMiniMonthProxy", "_OBJC_CLASS_$_CalUIAXScrollView", "_OBJC_CLASS_$_CalUIAXTextField",
	"_OBJC_CLASS_$_CalUIAccordionViewController", "_OBJC_CLASS_$_CalUIAlarmUtilities", "_OBJC_CLASS_$_CalUIAutoCompleteField",
	"_OBJC_CLASS_$_CalUIAutoCompleteFieldController", "_OBJC_CLASS_$_CalUIAutoLayout", "_OBJC_CLASS_$_CalUIBackgroundColorView",
	"_OBJC_CLASS_$_CalUIBackgroundImageView", "_OBJC_CLASS_$_CalUIBackgroundSegmentView", "_OBJC_CLASS_$_CalUIBoxOccurrenceContentView",
	"_OBJC_CLASS_$_CalUIBoxOccurrenceTravelTimeView", "_OBJC_CLASS_$_CalUICalendarColorSwatch", "_OBJC_CLASS_$_CalUICalendarInfoViewController",
	"_OBJC_CLASS_$_CalUICalendarPickerTouchBarItemController", "_OBJC_CLASS_$_CalUICandidateTouchBar", "_OBJC_CLASS_$_CalUICertificatePanelController",
	"_OBJC_CLASS_$_CalUIColorPicker", "_OBJC_CLASS_$_CalUIColorPickerButton", "_OBJC_CLASS_$_CalUIControlView",
	"_OBJC_CLASS_$_CalUICustomRecurrenceWindowController", "_OBJC_CLASS_$_CalUIDateItemView", "_OBJC_CLASS_$_CalUIDatePickerTouchBar",
	"_OBJC_CLASS_$_CalUIDateScrubberTouchBar", "_OBJC_CLASS_$_CalUIDateViewLabel", "_OBJC_CLASS_$_CalUIDayMiniMonthDayCell",
	"_OBJC_CLASS_$_CalUIDayMiniMonthView", "_OBJC_CLASS_$_CalUIDayMiniMonthWeekNameCell", "_OBJC_CLASS_$_CalUIDayViewAllDayView",
	"_OBJC_CLASS_$_CalUIDayViewGadget", "_OBJC_CLASS_$_CalUIDayViewGadgetController", "_OBJC_CLASS_$_CalUIDayViewGadgetDefaultAppearance",
	"_OBJC_CLASS_$_CalUIDayViewGadgetOccurrence", "_OBJC_CLASS_$_CalUIDayViewTimeLineView", "_OBJC_CLASS_$_CalUIDayViewVibrantTextField",
	"_OBJC_CLASS_$_CalUIDelayedHoverButton", "_OBJC_CLASS_$_CalUIDelayedHoverButtonTableCellView", "_OBJC_CLASS_$_CalUIDividerView",
	"_OBJC_CLASS_$_CalUIEKIdentityUtils", "_OBJC_CLASS_$_CalUIEqualWidthsSegmentedControl", "_OBJC_CLASS_$_CalUIEventTimeViewController",
	"_OBJC_CLASS_$_CalUIEventViewReportJunkControl", "_OBJC_CLASS_$_CalUIEventViewTouchBar", "_OBJC_CLASS_$_CalUIFastStackView",
	"_OBJC_CLASS_$_CalUIFlippedView", "_OBJC_CLASS_$_CalUIFontSmoothedTextField", "_OBJC_CLASS_$_CalUIGadgetViewTouchBar",
	"_OBJC_CLASS_$_CalUIHyperlinkButton", "_OBJC_CLASS_$_CalUIHyperlinkButtonCell", "_OBJC_CLASS_$_CalUIHyperlinkTextView",
	"_OBJC_CLASS_$_CalUIIntegerFormatter", "_OBJC_CLASS_$_CalUILabel", "_OBJC_CLASS_$_CalUILayerBackedView", "_OBJC_CLASS_$_CalUIListViewAllDayEventCell",
	"_OBJC_CLASS_$_CalUIListViewCell", "_OBJC_CLASS_$_CalUIListViewCellBackground", "_OBJC_CLASS_$_CalUIListViewReminderCell",
	"_OBJC_CLASS_$_CalUIListViewTimedEventCell", "_OBJC_CLASS_$_CalUILocationSearchManager", "_OBJC_CLASS_$_CalUILocationSuggestionManager",
	"_OBJC_CLASS_$_CalUILocationSuggestionResult", "_OBJC_CLASS_$_CalUILogSubsystem", "_OBJC_CLASS_$_CalUIMiniMonthViewFormatter",
	"_OBJC_CLASS_$_CalUIOccurrenceTableCellView", "_OBJC_CLASS_$_CalUIOccurrenceUtilities", "_OBJC_CLASS_$_CalUIPasswordPanelController",
	"_OBJC_CLASS_$_CalUIPopupContentView", "_OBJC_CLASS_$_CalUIPopupWindow", "_OBJC_CLASS_$_CalUIPopupWindowState",
	"_OBJC_CLASS_$_CalUIResettingScrollViewController", "_OBJC_CLASS_$_CalUIResizingTextField", "_OBJC_CLASS_$_CalUIRowView",
	"_OBJC_CLASS_$_CalUISuggestionsField", "_OBJC_CLASS_$_CalUISuggestionsFieldController", "_OBJC_CLASS_$_CalUISuggestionsTable",
	"_OBJC_CLASS_$_CalUISuggestionsWindow", "_OBJC_CLASS_$_CalUITextFieldCell", "_OBJC_CLASS_$_CalUITextFieldEditor",
	"_OBJC_CLASS_$_CalUITimeZoneCityPickerController", "_OBJC_CLASS_$_CalUITimeZonePicker", "_OBJC_CLASS_$_CalUITouchBarUtilities",
	"_OBJC_CLASS_$_CalUIUtilities", "_OBJC_CLASS_$_CalUIVibrantDividerRowView", "_OBJC_CLASS_$_CalUIVibrantView",
	"_OBJC_CLASS_$_CalUIViewWithCornerRadius", "_OBJC_CLASS_$_EKUIPopUpButton", "_OBJC_IVAR_$_CalUIDayMiniMonthDayCell._date", "_OBJC_METACLASS_$_AllDayContentView", "_OBJC_METACLASS_$_CALSoundFile",
	"_OBJC_METACLASS_$_CALSoundFileManager", "_OBJC_METACLASS_$_CachedMenuElement", "_OBJC_METACLASS_$_CalMenuItem",
	"_OBJC_METACLASS_$_CalUIAXMiniMonthProxy", "_OBJC_METACLASS_$_CalUIAXScrollView", "_OBJC_METACLASS_$_CalUIAXTextField",
	"_OBJC_METACLASS_$_CalUIAccordionViewController", "_OBJC_METACLASS_$_CalUIAlarmUtilities", "_OBJC_METACLASS_$_CalUIAutoCompleteField",
	"_OBJC_METACLASS_$_CalUIAutoCompleteFieldController", "_OBJC_METACLASS_$_CalUIAutoLayout", "_OBJC_METACLASS_$_CalUIBackgroundColorView",
	"_OBJC_METACLASS_$_CalUIBackgroundImageView", "_OBJC_METACLASS_$_CalUIBackgroundSegmentView", "_OBJC_METACLASS_$_CalUIBoxOccurrenceContentView",
	"_OBJC_METACLASS_$_CalUIBoxOccurrenceTravelTimeView", "_OBJC_METACLASS_$_CalUICalendarColorSwatch",
	"_OBJC_METACLASS_$_CalUICalendarInfoViewController", "_OBJC_METACLASS_$_CalUICalendarPickerTouchBarItemController",
	"_OBJC_METACLASS_$_CalUICandidateTouchBar", "_OBJC_METACLASS_$_CalUICertificatePanelController", "_OBJC_METACLASS_$_CalUIColorPicker",
	"_OBJC_METACLASS_$_CalUIColorPickerButton", "_OBJC_METACLASS_$_CalUIControlView", "_OBJC_METACLASS_$_CalUICustomRecurrenceWindowController",
	"_OBJC_METACLASS_$_CalUIDateItemView", "_OBJC_METACLASS_$_CalUIDatePickerTouchBar", "_OBJC_METACLASS_$_CalUIDateScrubberTouchBar",
	"_OBJC_METACLASS_$_CalUIDateViewLabel", "_OBJC_METACLASS_$_CalUIDayMiniMonthDayCell", "_OBJC_METACLASS_$_CalUIDayMiniMonthView",
	"_OBJC_METACLASS_$_CalUIDayMiniMonthWeekNameCell", "_OBJC_METACLASS_$_CalUIDayViewAllDayView", "_OBJC_METACLASS_$_CalUIDayViewGadget",
	"_OBJC_METACLASS_$_CalUIDayViewGadgetController", "_OBJC_METACLASS_$_CalUIDayViewGadgetDefaultAppearance",
	"_OBJC_METACLASS_$_CalUIDayViewGadgetOccurrence", "_OBJC_METACLASS_$_CalUIDayViewTimeLineView", "_OBJC_METACLASS_$_CalUIDayViewVibrantTextField",
	"_OBJC_METACLASS_$_CalUIDelayedHoverButton", "_OBJC_METACLASS_$_CalUIDelayedHoverButtonTableCellView", "_OBJC_METACLASS_$_CalUIDividerView",
	"_OBJC_METACLASS_$_CalUIEKIdentityUtils", "_OBJC_METACLASS_$_CalUIEqualWidthsSegmentedControl", "_OBJC_METACLASS_$_CalUIEventTimeViewController",
	"_OBJC_METACLASS_$_CalUIEventViewReportJunkControl", "_OBJC_METACLASS_$_CalUIEventViewTouchBar", "_OBJC_METACLASS_$_CalUIFastStackView",
	"_OBJC_METACLASS_$_CalUIFlippedView", "_OBJC_METACLASS_$_CalUIFontSmoothedTextField", "_OBJC_METACLASS_$_CalUIGadgetViewTouchBar",
	"_OBJC_METACLASS_$_CalUIHyperlinkButton", "_OBJC_METACLASS_$_CalUIHyperlinkButtonCell", "_OBJC_METACLASS_$_CalUIHyperlinkTextView",
	"_OBJC_METACLASS_$_CalUIIntegerFormatter", "_OBJC_METACLASS_$_CalUILabel", "_OBJC_METACLASS_$_CalUILayerBackedView",
	"_OBJC_METACLASS_$_CalUIListViewAllDayEventCell", "_OBJC_METACLASS_$_CalUIListViewCell", "_OBJC_METACLASS_$_CalUIListViewCellBackground",
	"_OBJC_METACLASS_$_CalUIListViewReminderCell", "_OBJC_METACLASS_$_CalUIListViewTimedEventCell", "_OBJC_METACLASS_$_CalUILocationSearchManager",
	"_OBJC_METACLASS_$_CalUILocationSuggestionManager", "_OBJC_METACLASS_$_CalUILocationSuggestionResult", "_OBJC_METACLASS_$_CalUILogSubsystem",
	"_OBJC_METACLASS_$_CalUIMiniMonthViewFormatter", "_OBJC_METACLASS_$_CalUIOccurrenceTableCellView", "_OBJC_METACLASS_$_CalUIOccurrenceUtilities",
	"_OBJC_METACLASS_$_CalUIPasswordPanelController", "_OBJC_METACLASS_$_CalUIPopupContentView", "_OBJC_METACLASS_$_CalUIPopupWindow",
	"_OBJC_METACLASS_$_CalUIPopupWindowState", "_OBJC_METACLASS_$_CalUIResettingScrollViewController", "_OBJC_METACLASS_$_CalUIResizingTextField",
	"_OBJC_METACLASS_$_CalUIRowView", "_OBJC_METACLASS_$_CalUISuggestionsField", "_OBJC_METACLASS_$_CalUISuggestionsFieldController",
	"_OBJC_METACLASS_$_CalUISuggestionsTable", "_OBJC_METACLASS_$_CalUISuggestionsWindow", "_OBJC_METACLASS_$_CalUITextFieldCell",
	"_OBJC_METACLASS_$_CalUITextFieldEditor", "_OBJC_METACLASS_$_CalUITimeZoneCityPickerController", "_OBJC_METACLASS_$_CalUITimeZonePicker",
	"_OBJC_METACLASS_$_CalUITouchBarUtilities", "_OBJC_METACLASS_$_CalUIUtilities", "_OBJC_METACLASS_$_CalUIVibrantDividerRowView",
	"_OBJC_METACLASS_$_CalUIVibrantView", "_OBJC_METACLASS_$_CalUIViewWithCornerRadius", "_OBJC_METACLASS_$_EKUIPopUpButton",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kClassCount = 92,
};

static int ends_with(const char *s, const char *suf) {
	size_t n = s ? strlen(s) : 0, m = suf ? strlen(suf) : 0;
	return s && suf && n >= m && strcmp(s + (n - m), suf) == 0;
}
static int cmp_strp(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

static int dylib_name(const struct load_command *lc, const char **out)
{
	if (lc->cmdsize < sizeof(struct dylib_command)) return -1;
	uint32_t noff = ((const struct dylib_command *)lc)->dylib.name.offset;
	if (noff < sizeof(struct dylib_command) || noff >= lc->cmdsize) return -1;
	const char *name = (const char *)lc + noff;
	if (!memchr(name, '\0', (size_t)(lc->cmdsize - noff))) return -1;
	*out = name;
	return 0;
}

static int select_slice(const uint8_t *buf, size_t sz, const struct mach_header_64 *loaded,
                        const uint8_t **out_base, size_t *out_sz)
{
	if (sz < sizeof(struct mach_header_64)) return -1;
	uint32_t magic; memcpy(&magic, buf, sizeof(magic));
	if (magic == MH_MAGIC_64) {
		if ((((const struct mach_header_64 *)buf)->cputype & CPU_ARCH_ABI64) == 0) return -1;
		*out_base = buf; *out_sz = sz; return 0;
	}
	if (magic != FAT_CIGAM || sz < sizeof(struct fat_header)) return -1;
	uint32_t nfat = OSSwapBigToHostInt32(((const struct fat_header *)buf)->nfat_arch);
	if (nfat > (sz - sizeof(struct fat_header)) / sizeof(struct fat_arch)) return -1;
	const struct fat_arch *fa = (const struct fat_arch *)(buf + sizeof(struct fat_header));
	int found = 0;
	for (uint32_t i = 0; i < nfat; ++i) {
		cpu_type_t ct = (cpu_type_t)OSSwapBigToHostInt32(fa[i].cputype);
		cpu_subtype_t cs = (cpu_subtype_t)OSSwapBigToHostInt32(fa[i].cpusubtype);
		if ((ct & CPU_ARCH_ABI64) == 0) { fprintf(stderr, "FAIL fat: non-64-bit slice\n"); return -1; }
		if (ct == loaded->cputype && (cs & ~CPU_SUBTYPE_MASK) == (loaded->cpusubtype & ~CPU_SUBTYPE_MASK)) {
			uint32_t off = OSSwapBigToHostInt32(fa[i].offset), ssz = OSSwapBigToHostInt32(fa[i].size);
			if (off > sz || ssz > sz - off || ssz < sizeof(struct mach_header_64)) return -1;
			*out_base = buf + off; *out_sz = ssz; found = 1;
		}
	}
	return found ? 0 : -1;
}

static int is_adhoc_sig(const uint8_t *base, size_t sz, uint32_t off, uint32_t dsz)
{
	if (off > sz || dsz > sz - off || dsz < 12) return 0;
	const uint8_t *sb = base + off;
	uint32_t magic, len, cnt;
	memcpy(&magic, sb, 4); memcpy(&len, sb + 4, 4); memcpy(&cnt, sb + 8, 4);
	magic = OSSwapBigToHostInt32(magic); len = OSSwapBigToHostInt32(len); cnt = OSSwapBigToHostInt32(cnt);
	if (magic != 0xfade0cc0U || len < 12 || len > dsz || cnt > (len - 12) / 8) return 0;
	for (uint32_t i = 0; i < cnt; ++i) {
		uint32_t btype, boff;
		memcpy(&btype, sb + 12 + i * 8, 4); memcpy(&boff, sb + 16 + i * 8, 4);
		btype = OSSwapBigToHostInt32(btype); boff = OSSwapBigToHostInt32(boff);
		if (btype != 0 || boff > len || len - boff < 16) continue;
		uint32_t cm, cl, cf;
		memcpy(&cm, sb + boff, 4); memcpy(&cl, sb + boff + 4, 4); memcpy(&cf, sb + boff + 12, 4);
		cm = OSSwapBigToHostInt32(cm); cl = OSSwapBigToHostInt32(cl); cf = OSSwapBigToHostInt32(cf);
		return cm == 0xfade0c02U && cl >= 16 && cl <= len - boff && (cf & 0x2U) != 0;
	}
	return 0;
}

static int check_macho(const uint8_t *base, size_t sz)
{
	const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
	if (sz < sizeof(*mh) || mh->magic != MH_MAGIC_64 || mh->sizeofcmds > sz - sizeof(*mh)) { fprintf(stderr, "FAIL macho: header\n"); return 1; }
	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, sym_n = 0, dysym_n = 0, csig_n = 0, csig_ok = 0;
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, has_ext = 0, nextdef = 0;
	struct symtab_command st = {0};
	const uint8_t *cmds = base + sizeof(*mh);
	int f = 0;
	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (mh->sizeofcmds - off < sizeof(struct load_command)) { fprintf(stderr, "FAIL macho: trunc lc\n"); return f + 1; }
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) { fprintf(stderr, "FAIL macho: bad cmdsize\n"); return f + 1; }
		if (lc->cmd == LC_ID_DYLIB) {
			++id_n; const char *nm = NULL;
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dylib_name(lc, &nm) != 0 || !ends_with(nm, kTail) ||
			    dc->dylib.compatibility_version != kCompatVer || dc->dylib.current_version != kCurVer) { fprintf(stderr, "FAIL macho: bad LC_ID_DYLIB\n"); ++f; }
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB || lc->cmd == LC_REEXPORT_DYLIB ||
		           lc->cmd == LC_LOAD_UPWARD_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
			const char *nm = NULL;
			if (dylib_name(lc, &nm) != 0) { fprintf(stderr, "FAIL macho: bad dylib name\n"); ++f; }
			else if (lc->cmd != LC_LOAD_DYLIB) { fprintf(stderr, "FAIL macho: non-LOAD dep %s\n", nm); ++extra_n; }
			else {
				++load_n;
				if (ends_with(nm, "/libSystem.B.dylib") || strcmp(nm, "libSystem.B.dylib") == 0) ++has_sys;
				else if (ends_with(nm, "/libobjc.A.dylib") || strcmp(nm, "libobjc.A.dylib") == 0) ++has_objc;
				else if (strstr(nm, "/Foundation.framework/") && ends_with(nm, "/Foundation")) ++has_fnd;
				else if (strstr(nm, "/AppKit.framework/") && ends_with(nm, "/AppKit")) ++has_ext;
				else { fprintf(stderr, "FAIL macho: unexpected dep %s\n", nm); ++f; }
			}
		} else if (lc->cmd == LC_SYMTAB && lc->cmdsize >= sizeof(st)) { ++sym_n; memcpy(&st, lc, sizeof(st)); }
		else if (lc->cmd == LC_DYSYMTAB && lc->cmdsize >= sizeof(struct dysymtab_command)) { ++dysym_n; nextdef = ((const struct dysymtab_command *)lc)->nextdefsym; }
		else if (lc->cmd == LC_CODE_SIGNATURE) {
			++csig_n;
			if (lc->cmdsize >= sizeof(struct linkedit_data_command)) {
				const struct linkedit_data_command *cs = (const struct linkedit_data_command *)lc;
				if (is_adhoc_sig(base, sz, cs->dataoff, cs->datasize)) ++csig_ok;
			}
		}
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 4 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || has_ext != 1 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, has_ext, extra_n, nextdef, csig_ok, csig_n);
		return f + 1;
	}
	if (st.symoff > sz || st.nsyms > (sz - st.symoff) / sizeof(struct nlist_64) ||
	    st.stroff > sz || st.strsize > sz - st.stroff) { fprintf(stderr, "FAIL symtab bounds\n"); return f + 1; }
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st.symoff);
	const char *strtab = (const char *)(base + st.stroff);
	const char *found[kExpectedCount + 1]; int count = 0;
	for (uint32_t i = 0; i < st.nsyms; ++i) {
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		uint32_t sx = syms[i].n_un.n_strx;
		if (sx >= st.strsize || !memchr(strtab + sx, '\0', st.strsize - sx)) { fprintf(stderr, "FAIL strx\n"); return f + 1; }
		const char *nm = strtab + sx;
		if (strstr(nm, "_OBJC_IVAR_") && strcmp(nm, "_OBJC_IVAR_$_CalUIDayMiniMonthDayCell._date") != 0) { fprintf(stderr, "FAIL ivar leak %s\n", nm); ++f; }
		if (count < kExpectedCount + 1) found[count] = nm;
		++count;
	}
	if (count != kExpectedCount) { fprintf(stderr, "FAIL export count=%d\n", count); return f + 1; }
	qsort(found, (size_t)count, sizeof(found[0]), cmp_strp);
	for (int i = 0; i < kExpectedCount; ++i)
		if (strcmp(found[i], kExpectedSyms[i]) != 0) { fprintf(stderr, "FAIL exp[%d]=%s\n", i, found[i]); ++f; }
	return f;
}

static int check_sym_owner(const void *addr, const void *fbase, const char *sym)
{
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!addr || dladdr(addr, &di) == 0 || di.dli_fbase != fbase || di.dli_saddr != addr ||
	    !di.dli_sname || strcmp(di.dli_sname, sym) != 0) { fprintf(stderr, "FAIL dladdr %s\n", sym); return 1; }
	return 0;
}

// The classes that do not derive from NSObject directly.
static const struct { const char *name; const char *super; } kSupers[] = {
	{"AllDayContentView", "NSView"},
	{"CalMenuItem", "NSMenuItem"},
	{"CalUIAXMiniMonthProxy", "NSAccessibilityElement"},
	{"CalUIAXScrollView", "NSScrollView"},
	{"CalUIAXTextField", "NSTextField"},
	{"CalUIAccordionViewController", "NSViewController"},
	{"CalUIAutoCompleteField", "CalUISuggestionsField"},
	{"CalUIAutoCompleteFieldController", "CalUISuggestionsFieldController"},
	{"CalUIBackgroundColorView", "NSView"},
	{"CalUIBackgroundImageView", "NSView"},
	{"CalUIBackgroundSegmentView", "CalUIFastStackView"},
	{"CalUIBoxOccurrenceContentView", "CalUILayerBackedView"},
	{"CalUIBoxOccurrenceTravelTimeView", "CalUILayerBackedView"},
	{"CalUICalendarInfoViewController", "NSViewController"},
	{"CalUIColorPicker", "NSView"},
	{"CalUIColorPickerButton", "NSButton"},
	{"CalUIControlView", "NSView"},
	{"CalUICustomRecurrenceWindowController", "NSWindowController"},
	{"CalUIDateItemView", "NSScrubberItemView"},
	{"CalUIDateViewLabel", "NSTextField"},
	{"CalUIDayMiniMonthDayCell", "NSTextFieldCell"},
	{"CalUIDayMiniMonthView", "NSView"},
	{"CalUIDayMiniMonthWeekNameCell", "NSTextFieldCell"},
	{"CalUIDayViewAllDayView", "CalUILayerBackedView"},
	{"CalUIDayViewGadget", "NSView"},
	{"CalUIDayViewGadgetController", "NSViewController"},
	{"CalUIDayViewGadgetOccurrence", "CalUIBoxOccurrenceContentView"},
	{"CalUIDayViewTimeLineView", "CalUILayerBackedView"},
	{"CalUIDayViewVibrantTextField", "NSTextField"},
	{"CalUIDelayedHoverButton", "NSButton"},
	{"CalUIDelayedHoverButtonTableCellView", "NSTableCellView"},
	{"CalUIDividerView", "NSView"},
	{"CalUIEqualWidthsSegmentedControl", "NSSegmentedControl"},
	{"CalUIEventTimeViewController", "NSViewController"},
	{"CalUIEventViewReportJunkControl", "NSView"},
	{"CalUIFastStackView", "NSView"},
	{"CalUIFlippedView", "NSView"},
	{"CalUIFontSmoothedTextField", "CalUIAXTextField"},
	{"CalUIHyperlinkButton", "NSButton"},
	{"CalUIHyperlinkButtonCell", "NSButtonCell"},
	{"CalUIHyperlinkTextView", "NSTextView"},
	{"CalUIIntegerFormatter", "NSNumberFormatter"},
	{"CalUILabel", "NSTextField"},
	{"CalUILayerBackedView", "NSView"},
	{"CalUIListViewAllDayEventCell", "CalUIListViewCell"},
	{"CalUIListViewCell", "NSView"},
	{"CalUIListViewCellBackground", "CalUILayerBackedView"},
	{"CalUIListViewReminderCell", "CalUIListViewCell"},
	{"CalUIListViewTimedEventCell", "CalUIListViewCell"},
	{"CalUIOccurrenceTableCellView", "NSTableCellView"},
	{"CalUIPopupContentView", "NSView"},
	{"CalUIPopupWindow", "NSWindow"},
	{"CalUIResettingScrollViewController", "NSViewController"},
	{"CalUIResizingTextField", "NSTextField"},
	{"CalUIRowView", "NSView"},
	{"CalUISuggestionsField", "CalUIResizingTextField"},
	{"CalUISuggestionsTable", "NSTableView"},
	{"CalUISuggestionsWindow", "NSWindow"},
	{"CalUITextFieldCell", "NSTextFieldCell"},
	{"CalUITextFieldEditor", "NSTextView"},
	{"CalUITimeZonePicker", "EKUIPopUpButton"},
	{"CalUIVibrantDividerRowView", "NSTableRowView"},
	{"CalUIVibrantView", "NSView"},
	{"CalUIViewWithCornerRadius", "CalUILayerBackedView"},
	{"EKUIPopUpButton", "NSPopUpButton"},
};

static int check_class(void *h, const void *fbase, const char *name)
{
	Class cls = objc_getClass(name);
	const char *super = "NSObject";
	for (size_t i = 0; i < sizeof(kSupers) / sizeof(kSupers[0]); ++i)
		if (strcmp(kSupers[i].name, name) == 0) super = kSupers[i].super;
	if (!cls || NSClassFromString([NSString stringWithUTF8String:name]) != cls ||
	    !class_getSuperclass(cls) || strcmp(class_getName(class_getSuperclass(cls)), super) != 0) { fprintf(stderr, "FAIL class %s\n", name); return 1; }
	char csym[128], msym[128];
	snprintf(csym, sizeof(csym), "OBJC_CLASS_$_%s", name); snprintf(msym, sizeof(msym), "OBJC_METACLASS_$_%s", name);
	void *cp = dlsym(h, csym), *mp = dlsym(h, msym);
	int f = check_sym_owner(cp, fbase, csym) + check_sym_owner(mp, fbase, msym);
	if ((Class)cp != cls || (Class)mp != object_getClass(cls)) { fprintf(stderr, "FAIL class sym mismatch %s\n", name); ++f; }
	unsigned int ivc = 0; Ivar *iv = class_copyIvarList(cls, &ivc); free(iv);
	if (ivc != (strcmp(name, "CalUIDayMiniMonthDayCell") == 0)) { fprintf(stderr, "FAIL ivars %s=%u\n", name, ivc); ++f; }
	id inst = nil;
	@try { inst = [[cls alloc] init]; } @catch (NSException *e) {
		if ([[e name] isEqual:@"NSWindowServerCommunicationException"]) { printf("SKIP instance of %s: no window server\n", name); return f; }
		fprintf(stderr, "%s init: %s\n", name, [[e name] UTF8String]);
	}
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	[inst release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		const char *path = NULL; const struct mach_header_64 *hdr = NULL;
		for (uint32_t i = 0; i < _dyld_image_count(); ++i) {
			const char *nm = _dyld_get_image_name(i);
			if (ends_with(nm, kTail)) { path = nm; hdr = (const struct mach_header_64 *)_dyld_get_image_header(i); break; }
		}
		if (!path || !hdr) { fprintf(stderr, "FAIL image not loaded\n"); return 1; }
		int fd = open(path, O_RDONLY); struct stat st;
		if (fd < 0 || fstat(fd, &st) != 0 || st.st_size <= 0) { if (fd >= 0) close(fd); fprintf(stderr, "FAIL open\n"); return 1; }
		size_t fsz = (size_t)st.st_size; uint8_t *buf = malloc(fsz);
		if (!buf || pread(fd, buf, fsz, 0) != (ssize_t)fsz) { free(buf); close(fd); fprintf(stderr, "FAIL read\n"); return 1; }
		close(fd);
		const uint8_t *sb = NULL; size_t ss = 0;
		int f = select_slice(buf, fsz, hdr, &sb, &ss) == 0 ? check_macho(sb, ss) : 1;
		free(buf);
		(void)dlerror();
		void *h = dlopen(path, RTLD_LAZY | RTLD_NOLOAD);
		if (!h || dlerror()) { fprintf(stderr, "FAIL dlopen\n"); return 1; }
		for (int i = 0; i < kExpectedCount; ++i) f += check_sym_owner(dlsym(h, kExpectedSyms[i] + 1), hdr, kExpectedSyms[i] + 1);
		for (int i = 0; i < kClassCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) { fprintf(stderr, "FAIL class table\n"); ++f; continue; }
			f += check_class(h, hdr, kExpectedSyms[i] + 14);
		}
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL calendarui_test: %d\n", f); return 1; }
		printf("PASS: calendarui_test\n");
		return 0;
	}
}
