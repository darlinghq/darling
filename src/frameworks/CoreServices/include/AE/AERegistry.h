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

#ifndef __AE_AEREGISTRY_H__
#define __AE_AEREGISTRY_H__

#include <AE/AEDataModel.h>

// Descriptor types of the standard Apple event suites
enum {
	// a LongDateTime (CarbonCore/DateTimeUtils.h)
	typeLongDateTime = 'ldt ',
	// a script object
	typeScript = 'scpt',
};


// The Core suite: the class of the standard events, and the event that sets the data of an object
enum {
	kAECoreSuite = 'core',
	kAESetData = 'setd',
};

// The comparison operators of object specifier tests
enum {
	kAEGreaterThan = '>   ',
	kAEGreaterThanEquals = '>=  ',
	kAEEquals = '=   ',
	kAELessThan = '<   ',
	kAELessThanEquals = '<=  ',
	kAEBeginsWith = 'bgwt',
	kAEEndsWith = 'ends',
	kAEContains = 'cont',
};

#endif
