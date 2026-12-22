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

#include <Foundation/Foundation.h>

extern NSString * const CNLabelContactRelationCousin API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCousinFathersBrothersDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCousinFathersBrothersSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCousinFathersSistersDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCousinFathersSistersSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCousinGrandparentsSiblingsChild API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCousinGrandparentsSiblingsDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCousinGrandparentsSiblingsSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCousinMothersBrothersDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCousinMothersBrothersSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCousinMothersSistersDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCousinMothersSistersSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCousinOrSiblingsChild API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCousinParentsSiblingsChild API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCousinParentsSiblingsDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCousinParentsSiblingsSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationElderCousin API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationElderCousinFathersBrothersDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationElderCousinFathersBrothersSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationElderCousinFathersSistersDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationElderCousinFathersSistersSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationElderCousinMothersBrothersDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationElderCousinMothersBrothersSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationElderCousinMothersSiblingsDaughterOrFathersSistersDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationElderCousinMothersSiblingsSonOrFathersSistersSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationElderCousinMothersSistersDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationElderCousinMothersSistersSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationElderCousinParentsSiblingsDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationElderCousinParentsSiblingsSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungerCousin API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungerCousinFathersBrothersDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungerCousinFathersBrothersSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungerCousinFathersSistersDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungerCousinFathersSistersSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungerCousinMothersBrothersDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungerCousinMothersBrothersSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungerCousinMothersSiblingsDaughterOrFathersSistersDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungerCousinMothersSiblingsSonOrFathersSistersSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungerCousinMothersSistersDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungerCousinMothersSistersSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungerCousinParentsSiblingsDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungerCousinParentsSiblingsSon API_AVAILABLE(macos(10.15));

@interface CNContactRelation : NSObject

@end
