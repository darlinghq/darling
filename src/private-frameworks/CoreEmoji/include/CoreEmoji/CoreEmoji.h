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

#ifndef _CoreEmoji_H_
#define _CoreEmoji_H_

#include <CoreFoundation/CoreFoundation.h>

CF_EXTERN_C_BEGIN

typedef const struct __CEMEmojiToken* CEMEmojiTokenRef;

/* Character-level queries follow the Unicode Emoji property (see PROVENANCE.md). */
Boolean CEMLongCharacterIsEmoji(UTF32Char character);
CFCharacterSetRef CEMCreateEmojiCharacterSet(void);
CFCharacterSetRef CEMGetSharedEmojiCharacterSet(void);

/* String-level queries recognise UTS #51 emoji sequences. */
Boolean CEMStringContainsEmoji(CFStringRef string);
Boolean CEMStringIsSingleEmoji(CFStringRef string);
CFStringRef CEMCreateStringByStrippingEmojiCharacters(CFStringRef string);

CEMEmojiTokenRef CEMEmojiTokenCreateWithString(CFStringRef string);
CEMEmojiTokenRef CEMEmojiTokenCreateWithLongCharacter(UTF32Char character);
CFStringRef CEMEmojiTokenGetString(CEMEmojiTokenRef token);

CF_EXTERN_C_END

#endif
