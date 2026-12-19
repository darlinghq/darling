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

#ifndef _NLSCRIPT_H_
#define _NLSCRIPT_H_

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSString *NLScript NS_TYPED_EXTENSIBLE_ENUM API_AVAILABLE(macos(14.0));

// NLScript.h in the macOS SDK documents BCP-47 script tags "Latn" (Latin) and "Cyrl" (Cyrillic)
// explicitly in comments. The remaining NLScript* constants have no literal values stated in
// public headers and are omitted until verified without guessing.
extern NLScript const NLScriptCyrillic API_AVAILABLE(macos(14.0));
extern NLScript const NLScriptLatin API_AVAILABLE(macos(14.0));

NS_ASSUME_NONNULL_END

#endif
