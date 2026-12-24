/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

// 17 public constants: accessibility text attributes and the visible name key.
// Nothing in Darling produces these attributes. Values are those of macOS 26.7.3.
// Test: tests/src/accessibility_text_attribute_names.c

#include <CoreFoundation/CoreFoundation.h>
#include <HIServices/AXTextAttributedString.h>

CFStringRef kAXAttachmentTextAttribute = CFSTR("AXAttachment");
CFStringRef kAXAutocorrectedTextAttribute = CFSTR("AXAutocorrected");
CFStringRef kAXBackgroundColorTextAttribute = CFSTR("AXBackgroundColor");
CFStringRef kAXForegoundColorTextAttribute = CFSTR("AXForegroundColor");
CFStringRef kAXListItemIndexTextAttribute = CFSTR("AXListItemIndex");
CFStringRef kAXListItemLevelTextAttribute = CFSTR("AXListItemLevel");
CFStringRef kAXListItemPrefixTextAttribute = CFSTR("AXListItemPrefix");
CFStringRef kAXMarkedMisspelledTextAttribute = CFSTR("AXMarkedMisspelled");
CFStringRef kAXMisspelledTextAttribute = CFSTR("AXMisspelled");
CFStringRef kAXNaturalLanguageTextAttribute = CFSTR("AXNaturalLanguage");
CFStringRef kAXReplacementStringTextAttribute = CFSTR("AXReplacementString");
CFStringRef kAXShadowTextAttribute = CFSTR("AXShadow");
CFStringRef kAXStrikethroughColorTextAttribute = CFSTR("AXStrikethroughColor");
CFStringRef kAXStrikethroughTextAttribute = CFSTR("AXStrikethrough");
CFStringRef kAXSuperscriptTextAttribute = CFSTR("AXSuperscript");
CFStringRef kAXUnderlineColorTextAttribute = CFSTR("AXUnderlineColor");
CFStringRef kAXVisibleNameKey = CFSTR("AXVisibleName");
