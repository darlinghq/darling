/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#import <CloudKit/CKError.h>

// Secure coding does not check plain property list values (strings, numbers, data) against the class asked
// for, so initWithCoder: has to.
static inline void CKFailDecoding(NSCoder *coder, NSString *key)
{
    NSString *description = [NSString stringWithFormat:@"The value for %@ has an unexpected class", key];
    [coder failWithError:[NSError errorWithDomain:NSCocoaErrorDomain code:NSCoderReadCorruptError
                                         userInfo:@{NSLocalizedDescriptionKey: description}]];
}

// The value under key, or nil. A value of another class fails the decode and sets *failed.
static inline id CKDecodeObject(NSCoder *coder, Class cls, NSString *key, BOOL *failed)
{
    id value = [coder decodeObjectOfClass:cls forKey:key];
    if (value == nil || [value isKindOfClass:cls])
        return value;
    CKFailDecoding(coder, key);
    *failed = YES;
    return nil;
}
