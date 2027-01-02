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

#ifndef CONTACTS_CNCONTACTRELATION_H
#define CONTACTS_CNCONTACTRELATION_H

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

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
extern NSString * const CNLabelContactRelationBrotherInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationBrotherInLawElderSistersHusband API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationBrotherInLawHusbandsBrother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationBrotherInLawHusbandsSistersHusband API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationBrotherInLawSistersHusband API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationBrotherInLawSpousesBrother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationBrotherInLawWifesBrother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationBrotherInLawWifesSistersHusband API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationBrotherInLawYoungerSistersHusband API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationChildInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCoBrotherInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCoFatherInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCoMotherInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCoParentInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCoSiblingInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationCoSisterInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationDaughterInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationDaughterInLawOrSisterInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationDaughterInLawOrStepdaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationElderBrotherInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationElderSiblingInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationElderSisterInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationFatherInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationFatherInLawHusbandsFather API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationFatherInLawOrStepfather API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationFatherInLawWifesFather API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationMotherInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationMotherInLawHusbandsMother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationMotherInLawOrStepmother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationMotherInLawWifesMother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationParentInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationSiblingInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationSisterInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationSisterInLawBrothersWife API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationSisterInLawElderBrothersWife API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationSisterInLawHusbandsBrothersWife API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationSisterInLawHusbandsSister API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationSisterInLawSpousesSister API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationSisterInLawWifesBrothersWife API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationSisterInLawWifesSister API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationSisterInLawYoungerBrothersWife API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationSonInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationSonInLawOrBrotherInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationSonInLawOrStepson API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungerBrotherInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungerSiblingInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungerSisterInLaw API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationAunt API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationAuntFathersBrothersWife API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationAuntFathersElderBrothersWife API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationAuntFathersElderSister API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationAuntFathersSister API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationAuntFathersYoungerBrothersWife API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationAuntFathersYoungerSister API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationAuntMothersBrothersWife API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationAuntMothersElderSister API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationAuntMothersSister API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationAuntMothersYoungerSister API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationAuntParentsElderSister API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationAuntParentsSister API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationAuntParentsYoungerSister API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationNephew API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationNephewBrothersSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationNephewBrothersSonOrHusbandsSiblingsSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationNephewOrCousin API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationNephewSistersSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationNephewSistersSonOrWifesSiblingsSon API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationNiece API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationNieceBrothersDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationNieceBrothersDaughterOrHusbandsSiblingsDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationNieceOrCousin API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationNieceSistersDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationNieceSistersDaughterOrWifesSiblingsDaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationParentsElderSibling API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationParentsSibling API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationParentsSiblingFathersElderSibling API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationParentsSiblingFathersSibling API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationParentsSiblingFathersYoungerSibling API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationParentsSiblingMothersElderSibling API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationParentsSiblingMothersSibling API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationParentsSiblingMothersYoungerSibling API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationParentsYoungerSibling API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationUncle API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationUncleFathersBrother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationUncleFathersElderBrother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationUncleFathersElderSistersHusband API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationUncleFathersSistersHusband API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationUncleFathersYoungerBrother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationUncleFathersYoungerSistersHusband API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationUncleMothersBrother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationUncleMothersElderBrother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationUncleMothersSistersHusband API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationUncleMothersYoungerBrother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationUncleParentsBrother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationUncleParentsElderBrother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationUncleParentsYoungerBrother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationAssistant API_AVAILABLE(macos(10.11));
extern NSString * const CNLabelContactRelationBoyfriend API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationBrother API_AVAILABLE(macos(10.11));
extern NSString * const CNLabelContactRelationChild API_AVAILABLE(macos(10.11));
extern NSString * const CNLabelContactRelationColleague API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationDaughter API_AVAILABLE(macos(10.13));
extern NSString * const CNLabelContactRelationElderBrother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationElderSibling API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationElderSister API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationEldestBrother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationEldestSister API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationFather API_AVAILABLE(macos(10.11));
extern NSString * const CNLabelContactRelationFemaleCousin API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationFemaleFriend API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationFemalePartner API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationFriend API_AVAILABLE(macos(10.11));
extern NSString * const CNLabelContactRelationGirlfriend API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationGirlfriendOrBoyfriend API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationHusband API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationMaleCousin API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationMaleFriend API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationMalePartner API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationManager API_AVAILABLE(macos(10.11));
extern NSString * const CNLabelContactRelationMother API_AVAILABLE(macos(10.11));
extern NSString * const CNLabelContactRelationParent API_AVAILABLE(macos(10.11));
extern NSString * const CNLabelContactRelationPartner API_AVAILABLE(macos(10.11));
extern NSString * const CNLabelContactRelationSibling API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationSiblingsChild API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationSister API_AVAILABLE(macos(10.11));
extern NSString * const CNLabelContactRelationSon API_AVAILABLE(macos(10.13));
extern NSString * const CNLabelContactRelationSpouse API_AVAILABLE(macos(10.11));
extern NSString * const CNLabelContactRelationStepbrother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationStepchild API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationStepdaughter API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationStepfather API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationStepmother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationStepparent API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationStepsister API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationStepson API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationTeacher API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationWife API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungerBrother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungerSibling API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungerSister API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungestBrother API_AVAILABLE(macos(10.15));
extern NSString * const CNLabelContactRelationYoungestSister API_AVAILABLE(macos(10.15));

// The name of a person related to a contact. How they are related is the label of the labeled value.
API_AVAILABLE(macos(10.11))
@interface CNContactRelation : NSObject <NSCopying, NSSecureCoding>

@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *name;

+ (instancetype)contactRelationWithName:(NSString *)name;
- (instancetype)initWithName:(NSString *)name;

@end

NS_ASSUME_NONNULL_END

#endif
