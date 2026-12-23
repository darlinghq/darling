// CFLAGS: -framework CoreFoundation -framework ApplicationServices
//
// Copyright (C) 2026 Darling developers
//
// 17 public constants: accessibility text attributes and the visible name key.
// Apple spells kAXForegoundColorTextAttribute without the r of foreground.
// Values are what a public-API program printed for each constant on macOS 26.7.3.
// Each constant is declared here, so the program links only if the symbol is exported.
// Prints OK, or one line per failure with a non-zero exit status.

#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>

extern CFStringRef kAXAttachmentTextAttribute;
extern CFStringRef kAXAutocorrectedTextAttribute;
extern CFStringRef kAXBackgroundColorTextAttribute;
extern CFStringRef kAXForegoundColorTextAttribute;
extern CFStringRef kAXListItemIndexTextAttribute;
extern CFStringRef kAXListItemLevelTextAttribute;
extern CFStringRef kAXListItemPrefixTextAttribute;
extern CFStringRef kAXMarkedMisspelledTextAttribute;
extern CFStringRef kAXMisspelledTextAttribute;
extern CFStringRef kAXNaturalLanguageTextAttribute;
extern CFStringRef kAXReplacementStringTextAttribute;
extern CFStringRef kAXShadowTextAttribute;
extern CFStringRef kAXStrikethroughColorTextAttribute;
extern CFStringRef kAXStrikethroughTextAttribute;
extern CFStringRef kAXSuperscriptTextAttribute;
extern CFStringRef kAXUnderlineColorTextAttribute;
extern CFStringRef kAXVisibleNameKey;

int main(void)
{
	int failures = 0;
	setvbuf(stdout, NULL, _IONBF, 0);

	const struct { const char *name; CFStringRef value; CFStringRef expected; } rows[] = {
		{ "kAXAttachmentTextAttribute", kAXAttachmentTextAttribute, CFSTR("AXAttachment") },
		{ "kAXAutocorrectedTextAttribute", kAXAutocorrectedTextAttribute, CFSTR("AXAutocorrected") },
		{ "kAXBackgroundColorTextAttribute", kAXBackgroundColorTextAttribute, CFSTR("AXBackgroundColor") },
		{ "kAXForegoundColorTextAttribute", kAXForegoundColorTextAttribute, CFSTR("AXForegroundColor") },
		{ "kAXListItemIndexTextAttribute", kAXListItemIndexTextAttribute, CFSTR("AXListItemIndex") },
		{ "kAXListItemLevelTextAttribute", kAXListItemLevelTextAttribute, CFSTR("AXListItemLevel") },
		{ "kAXListItemPrefixTextAttribute", kAXListItemPrefixTextAttribute, CFSTR("AXListItemPrefix") },
		{ "kAXMarkedMisspelledTextAttribute", kAXMarkedMisspelledTextAttribute, CFSTR("AXMarkedMisspelled") },
		{ "kAXMisspelledTextAttribute", kAXMisspelledTextAttribute, CFSTR("AXMisspelled") },
		{ "kAXNaturalLanguageTextAttribute", kAXNaturalLanguageTextAttribute, CFSTR("AXNaturalLanguage") },
		{ "kAXReplacementStringTextAttribute", kAXReplacementStringTextAttribute, CFSTR("AXReplacementString") },
		{ "kAXShadowTextAttribute", kAXShadowTextAttribute, CFSTR("AXShadow") },
		{ "kAXStrikethroughColorTextAttribute", kAXStrikethroughColorTextAttribute, CFSTR("AXStrikethroughColor") },
		{ "kAXStrikethroughTextAttribute", kAXStrikethroughTextAttribute, CFSTR("AXStrikethrough") },
		{ "kAXSuperscriptTextAttribute", kAXSuperscriptTextAttribute, CFSTR("AXSuperscript") },
		{ "kAXUnderlineColorTextAttribute", kAXUnderlineColorTextAttribute, CFSTR("AXUnderlineColor") },
		{ "kAXVisibleNameKey", kAXVisibleNameKey, CFSTR("AXVisibleName") },
	};
	for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
		if (rows[i].value == NULL || !CFEqual(rows[i].value, rows[i].expected)) {
			printf("FAIL: %s does not have its value\n", rows[i].name);
			failures++;
		}
	}

	if (!failures)
		printf("OK\n");
	return failures != 0;
}
