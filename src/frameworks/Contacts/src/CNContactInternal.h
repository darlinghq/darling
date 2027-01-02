/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

// Not installed.
#import <Contacts/CNContact.h>

// Every key of a contact except the identifier.
__attribute__((visibility("hidden"))) NSArray *CNContactAllKeys(void);

// The keys that a list of descriptors stands for.
__attribute__((visibility("hidden"))) NSSet *CNContactKeysOfDescriptors(NSArray *descriptors);

// An English name for a key, made from the key: "exampleKeyName" gives "Example key name". Darling's own wording.
// An acronym may only start a key.
__attribute__((visibility("hidden"))) NSString *CNNameFromKey(NSString *key);

// A description for debugging, in Darling's own format: the object and those of the keys that have a value in the source.
__attribute__((visibility("hidden"))) NSString *CNDescribe(id object, id source, NSArray *keys);

// A descriptor for several keys.
__attribute__((visibility("hidden"))) id<CNKeyDescriptor> CNContactDescriptorForKeys(NSArray *keys);

@interface CNContact (Internal)

// The values by key, without the empty ones. nil for the keys means that all are available.
- (instancetype)initWithIdentifier:(NSString *)identifier values:(NSDictionary *)values availableKeys:(NSSet *)keys;
- (NSDictionary *)_values;
- (NSSet *)_availableKeys;
- (void)_setValue:(id)value forContactKey:(NSString *)key;

@end
