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

#ifndef _CEM_CORE_H_
#define _CEM_CORE_H_

#include <stddef.h>
#include <stdint.h>

#define CEM_INTERNAL __attribute__((visibility("hidden")))

/* Pure UTF-32 emoji logic over the Unicode emoji-data properties; no CoreFoundation, so it is
 * unit-testable on any host. */

CEM_INTERNAL int CEMCoreIsEmoji(uint32_t c);             /* Emoji property */
CEM_INTERNAL int CEMCoreIsEmojiPresentation(uint32_t c);
CEM_INTERNAL int CEMCoreIsEmojiModifier(uint32_t c);
CEM_INTERNAL int CEMCoreIsEmojiModifierBase(uint32_t c);
CEM_INTERNAL size_t CEMCoreRunCount(void);
CEM_INTERNAL void CEMCoreGetRun(size_t index, uint32_t* lo, uint32_t* hi);

/* Length in code points of the emoji sequence starting at c[0] (UTS #51: presentation sequence,
 * modifier sequence, keycap, flag, tag sequence, or ZWJ sequence of those), or 0. */
CEM_INTERNAL size_t CEMCoreMatchSequence(const uint32_t* c, size_t n);

#endif
