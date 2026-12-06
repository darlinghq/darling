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

// What UINibDecoder and UINibEncoder share about the NIBArchive layout (described in
// UINibDecoder.m).

#import <Foundation/Foundation.h>

enum UINibValueType {
    UINibValueInt8 = 0,
    UINibValueInt16 = 1,
    UINibValueInt32 = 2,
    UINibValueInt64 = 3,
    // Read off ibtool output (macOS 26.7.3): the boolean keys that are YES by default
    // (NSAllowsKeyEquivalentLocalization, NSIsSeparator on a separator item) carry type 5,
    // those that are NO by default (NSHiddenInRepresentation) type 4.
    UINibValueFalse = 4,
    UINibValueTrue = 5,
    UINibValueFloat = 6,
    UINibValueDouble = 7,
    UINibValueData = 8,
    UINibValueNil = 9,
    UINibValueObject = 10,
};

// The key under which a collection stores each of its elements (a dictionary alternates key and
// value), and the key of the marker that opens such a collection.
#define UINibEncoderEmptyKeyName @"UINibEncoderEmptyKey"
#define UINibInlinedValueKeyName @"NSInlinedValue"

// Objects nest through references; archives nested deeper than any real nib are refused when
// read and are not written.
enum { UINibArchiveMaximumDepth = 512 };

// The header: the magic, then ten uint32 (format version, coder version, and the count and offset of
// the objects, keys, values and class names); a coder writes the versions below.
enum { UINibArchiveHeaderSize = 50, UINibArchiveFormatVersion = 1, UINibArchiveCoderVersion = 10 };
