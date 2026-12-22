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

struct UINibEncoderState;

// Writes the binary "NIBArchive" format that UINibDecoder reads (the format of the nibs and
// storyboards ibtool compiles). Keyed coding only: object graphs are encoded with
// -encodeObject:forKey: and friends, the way an NSKeyedArchiver would encode them. Every object is
// archived once, however many keys, collections and objects refer to it. The archive is complete
// after -finishEncoding.
//
// An encode message this class does not implement raises NSInvalidArchiveOperationException; any
// other selector it does not implement goes to the stub handler (it does nothing and answers zero).
@interface UINibEncoder : NSCoder {
@public
    // The data the archive is written to, as set by -initForWritingWithMutableData:. Xcode reads it directly (the
    // instance variable symbol is imported); macOS 26.1 types it NSMutableData (probe X83b).
    NSMutableData *data;
@private
    // Private state; declared here because the i386 legacy ABI has no @implementation ivars.
    struct UINibEncoderState *_s;
}

// The archive is appended to data by -finishEncoding.
- (instancetype) initForWritingWithMutableData: (NSMutableData *) data;

// Resolves the conditional references, writes the archive to the data and ends encoding: later
// encoding raises NSInvalidArchiveOperationException. Raises it too if an object failed to encode.
- (void) finishEncoding;

// Whether the members of an NSSet and the keys of an NSDictionary are archived sorted (YES on a
// new encoder): in -compare: order when they are all strings or all numbers, else in the
// collection's own order. With NO, every collection is archived in its own order.
- (BOOL) isUnorderedCollectionSortingEnabled;
- (void) setUnorderedCollectionSortingEnabled: (BOOL) enabled;

// Writes the entries of dictionary into the object being encoded as an inlined dictionary: the
// NSInlinedValue marker, then each key followed by its value. -encodeObject:forKey: of an
// NSDictionary archives it by sending this message to the encoder.
- (void) serializeDictionary: (NSDictionary *) dictionary;

@end
