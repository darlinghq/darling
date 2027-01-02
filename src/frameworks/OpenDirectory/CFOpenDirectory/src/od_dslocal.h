/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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

#ifndef _OD_DSLOCAL_H
#define _OD_DSLOCAL_H

#include <CoreFoundation/CoreFoundation.h>
#include <stdbool.h>

/*
 The records of the local directory node that don't come from the flat files.

 Each one is an XML property list, /var/db/dslocal/nodes/Default/users/<name>.plist
 or groups/<name>.plist: a dictionary whose values are arrays. Libinfo reads the
 same files, so a record is an account for getpwnam() and the others as soon as it
 has its numbers. Here the attributes have the names of the OpenDirectory API.

 Functions that change something return 0 or a kODError code. They need an
 effective uid of 0, take the lock of the node, and replace a file as a whole.
*/

#pragma GCC visibility push(hidden)

enum odds_type
{
	ODDS_USERS,
	ODDS_GROUPS,
};

enum odds_operation
{
	ODDS_SET,		// values replace those of the attribute; no values remove it
	ODDS_ADD,		// values are appended
	ODDS_REMOVE,	// values are taken away
};

struct odds_edit
{
	enum odds_operation operation;
	CFStringRef attribute;
	CFArrayRef values;
};

// The standard name of an attribute that was given by the native name under which it is stored
// ("dsAttrTypeNative:uid" is dsAttrTypeStandard:UniqueID); any other name as it is.
CFStringRef odds_standard_attribute(CFStringRef attribute);

// The record with the name or alias, NULL if there is none. Accounts of the flat files hide records.
CFDictionaryRef odds_copy_record(enum odds_type type, CFStringRef name);
CFArrayRef odds_copy_all_records(enum odds_type type);

// Is there an entry in the flat file, with that name to the letter?
bool odds_is_flat_account(enum odds_type type, CFStringRef name);
// The names of all entries
CFSetRef odds_copy_flat_names(enum odds_type type);

// Creates the record: attributes hold at least a name.
CFIndex odds_create(enum odds_type type, CFDictionaryRef attributes);
// Applies the edits to the record as it is now. *result is the changed record, for the caller to release.
CFIndex odds_update(enum odds_type type, CFStringRef name, const struct odds_edit* edits, CFIndex count,
		CFDictionaryRef* result);
CFIndex odds_delete(enum odds_type type, CFStringRef name);

// Applies one edit to a list of values, which may be NULL; the result is NULL with *error set if it can't be done.
CFArrayRef odds_copy_edited_values(CFArrayRef current, const struct odds_edit* edit, CFIndex* error);

// The lock that all changes of the node take; returns a descriptor to give back, or -1 with errno set.
int odds_lock(void);
void odds_unlock(int lock);

// Tells other processes that what they know about accounts may be out of date.
void odds_post_change(enum odds_type type);

// Error code for an errno value
CFIndex odds_error(int err);

#pragma GCC visibility pop

#endif
