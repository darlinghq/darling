/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#include "CEMCore.h"
#include "CEMEmojiData.inc"

#define ZWJ 0x200D
#define VS15 0xFE0E
#define VS16 0xFE0F
#define KEYCAP 0x20E3
#define TAG_BASE 0x1F3F4
#define TAG_LO 0xE0020
#define TAG_HI 0xE007E
#define TAG_CANCEL 0xE007F

static unsigned CEMFlags(uint32_t c)
{
	size_t lo = 0, hi = sizeof(CEMEmojiRuns) / sizeof(CEMEmojiRuns[0]);
	while (lo < hi) {
		size_t mid = lo + (hi - lo) / 2;
		if (c < CEMEmojiRuns[mid].lo)
			hi = mid;
		else if (c > CEMEmojiRuns[mid].hi)
			lo = mid + 1;
		else
			return CEMEmojiRuns[mid].flags;
	}
	return 0;
}

int CEMCoreIsEmoji(uint32_t c) { return (CEMFlags(c) & CEM_PROP_EMOJI) != 0; }
int CEMCoreIsEmojiPresentation(uint32_t c) { return (CEMFlags(c) & CEM_PROP_EMOJI_PRESENTATION) != 0; }
int CEMCoreIsEmojiModifier(uint32_t c) { return (CEMFlags(c) & CEM_PROP_EMOJI_MODIFIER) != 0; }
int CEMCoreIsEmojiModifierBase(uint32_t c) { return (CEMFlags(c) & CEM_PROP_EMOJI_MODIFIER_BASE) != 0; }

static int isRegionalIndicator(uint32_t c) { return c >= 0x1F1E6 && c <= 0x1F1FF; }
static int isKeycapBase(uint32_t c) { return c == '#' || c == '*' || (c >= '0' && c <= '9'); }

/* UTS #51 emoji_zwj_element: any Emoji-property character (emoji_character), optionally with VS16
 * (emoji_presentation_sequence) or a modifier (emoji_modifier_sequence). A following VS15 selects
 * text style, so it is not an element. Returns the element length, 0 if none. */
static size_t matchZwjElement(const uint32_t* c, size_t n)
{
	if (n == 0 || !CEMCoreIsEmoji(c[0]))
		return 0;
	if (n > 1 && c[1] == VS15)
		return 0;
	if (n > 1 && c[1] == VS16)
		return 2;
	if (n > 1 && CEMCoreIsEmojiModifierBase(c[0]) && CEMCoreIsEmojiModifier(c[1]))
		return 2;
	return 1;
}

size_t CEMCoreMatchSequence(const uint32_t* c, size_t n)
{
	if (n == 0)
		return 0;
	if (isKeycapBase(c[0])) {
		size_t at = (n > 1 && c[1] == VS16) ? 2 : 1;
		return (at < n && c[at] == KEYCAP) ? at + 1 : 0;
	}
	if (isRegionalIndicator(c[0]))
		return (n > 1 && isRegionalIndicator(c[1])) ? 2 : 0;
	if (c[0] == TAG_BASE && n > 2 && c[1] >= TAG_LO && c[1] <= TAG_HI) {
		size_t at = 1;
		while (at < n && c[at] >= TAG_LO && c[at] <= TAG_HI)
			at++;
		if (at < n && c[at] == TAG_CANCEL)
			return at + 1;
	}
	size_t first = matchZwjElement(c, n);
	if (!first)
		return 0;
	size_t len = first;
	while (len + 1 < n && c[len] == ZWJ) {
		size_t next = matchZwjElement(c + len + 1, n - len - 1);
		if (!next)
			break;
		len += 1 + next;
	}
	/* Outside a ZWJ sequence a bare text-default character is not emoji. */
	if (len == first && first == 1 && !CEMCoreIsEmojiPresentation(c[0]))
		return 0;
	return len;
}
