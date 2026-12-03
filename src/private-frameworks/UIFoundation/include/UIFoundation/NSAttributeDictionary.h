/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#include <Foundation/Foundation.h>

// These methods are not public API; +emptyAttributeDictionary and +newWithDictionary: were established by black-box
// observation of the system class, and newWithKey:object: is inferred from sibling +newWithDictionary: (see .m).
// The storage is declared here, not in the @implementation: the i386 slice uses the fragile ABI.
@interface NSAttributeDictionary : NSDictionary {
@private
    NSDictionary *_attributes;
}

+ (id)emptyAttributeDictionary;
+ (id)newWithDictionary:(NSDictionary *)dictionary;
+ (id)newWithKey:(id)key object:(id)object;
- (id)newWithKey:(id)key object:(id)object;

@end
