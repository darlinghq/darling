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
extern NSString * const CNLabelContactRelationGrandaunt API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGrandchild API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGrandchildOrSiblingsChild API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGranddaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGranddaughterDaughtersDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGranddaughterOrNiece API_AVAILABLE(macos(11.0));
extern NSString * const CNLabelContactRelationGranddaughterSonsDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGrandfather API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGrandfatherFathersFather API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGrandfatherMothersFather API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGrandmother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGrandmotherFathersMother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGrandmotherMothersMother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGrandnephew API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGrandnephewBrothersGrandson API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGrandnephewSistersGrandson API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGrandniece API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGrandnieceBrothersGranddaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGrandnieceSistersGranddaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGrandparent API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGrandson API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGrandsonDaughtersSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGrandsonOrNephew API_AVAILABLE(macos(11.0));
extern NSString * const CNLabelContactRelationGrandsonSonsSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGranduncle API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGreatGrandchild API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGreatGrandchildOrSiblingsGrandchild API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGreatGranddaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGreatGrandfather API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGreatGrandmother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGreatGrandparent API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGreatGrandson API_AVAILABLE(macos(10.15));

@interface CNContactRelation : NSObject

@end
