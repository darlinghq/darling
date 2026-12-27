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

#import <Contacts/CNContactRelation.h>
#import <darling-stub-forwarding.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/contacts_key_constants.m
NSString * const CNLabelContactRelationCousin = @"_$!<Cousin>!$_";
NSString * const CNLabelContactRelationCousinFathersBrothersDaughter = @"_$!<CousinFathersBrothersDaughter>!$_";
NSString * const CNLabelContactRelationCousinFathersBrothersSon = @"_$!<CousinFathersBrothersSon>!$_";
NSString * const CNLabelContactRelationCousinFathersSistersDaughter = @"_$!<CousinFathersSistersDaughter>!$_";
NSString * const CNLabelContactRelationCousinFathersSistersSon = @"_$!<CousinFathersSistersSon>!$_";
NSString * const CNLabelContactRelationCousinGrandparentsSiblingsChild = @"_$!<CousinGrandparentsSiblingsChild>!$_";
NSString * const CNLabelContactRelationCousinGrandparentsSiblingsDaughter = @"_$!<CousinGrandparentsSiblingsDaughter>!$_";
NSString * const CNLabelContactRelationCousinGrandparentsSiblingsSon = @"_$!<CousinGrandparentsSiblingsSon>!$_";
NSString * const CNLabelContactRelationCousinMothersBrothersDaughter = @"_$!<CousinMothersBrothersDaughter>!$_";
NSString * const CNLabelContactRelationCousinMothersBrothersSon = @"_$!<CousinMothersBrothersSon>!$_";
NSString * const CNLabelContactRelationCousinMothersSistersDaughter = @"_$!<CousinMothersSistersDaughter>!$_";
NSString * const CNLabelContactRelationCousinMothersSistersSon = @"_$!<CousinMothersSistersSon>!$_";
NSString * const CNLabelContactRelationCousinOrSiblingsChild = @"_$!<CousinOrSiblingsChild>!$_";
NSString * const CNLabelContactRelationCousinParentsSiblingsChild = @"_$!<CousinParentsSiblingsChild>!$_";
NSString * const CNLabelContactRelationCousinParentsSiblingsDaughter = @"_$!<CousinParentsSiblingsDaughter>!$_";
NSString * const CNLabelContactRelationCousinParentsSiblingsSon = @"_$!<CousinParentsSiblingsSon>!$_";
NSString * const CNLabelContactRelationElderCousin = @"_$!<ElderCousin>!$_";
NSString * const CNLabelContactRelationElderCousinFathersBrothersDaughter = @"_$!<ElderCousinFathersBrothersDaughter>!$_";
NSString * const CNLabelContactRelationElderCousinFathersBrothersSon = @"_$!<ElderCousinFathersBrothersSon>!$_";
NSString * const CNLabelContactRelationElderCousinFathersSistersDaughter = @"_$!<ElderCousinFathersSistersDaughter>!$_";
NSString * const CNLabelContactRelationElderCousinFathersSistersSon = @"_$!<ElderCousinFathersSistersSon>!$_";
NSString * const CNLabelContactRelationElderCousinMothersBrothersDaughter = @"_$!<ElderCousinMothersBrothersDaughter>!$_";
NSString * const CNLabelContactRelationElderCousinMothersBrothersSon = @"_$!<ElderCousinMothersBrothersSon>!$_";
NSString * const CNLabelContactRelationElderCousinMothersSiblingsDaughterOrFathersSistersDaughter = @"_$!<ElderCousinMothersSiblingsDaughterOrFathersSistersDaughter>!$_";
NSString * const CNLabelContactRelationElderCousinMothersSiblingsSonOrFathersSistersSon = @"_$!<ElderCousinMothersSiblingsSonOrFathersSistersSon>!$_";
NSString * const CNLabelContactRelationElderCousinMothersSistersDaughter = @"_$!<ElderCousinMothersSistersDaughter>!$_";
NSString * const CNLabelContactRelationElderCousinMothersSistersSon = @"_$!<ElderCousinMothersSistersSon>!$_";
NSString * const CNLabelContactRelationElderCousinParentsSiblingsDaughter = @"_$!<ElderCousinParentsSiblingsDaughter>!$_";
NSString * const CNLabelContactRelationElderCousinParentsSiblingsSon = @"_$!<ElderCousinParentsSiblingsSon>!$_";
NSString * const CNLabelContactRelationYoungerCousin = @"_$!<YoungerCousin>!$_";
NSString * const CNLabelContactRelationYoungerCousinFathersBrothersDaughter = @"_$!<YoungerCousinFathersBrothersDaughter>!$_";
NSString * const CNLabelContactRelationYoungerCousinFathersBrothersSon = @"_$!<YoungerCousinFathersBrothersSon>!$_";
NSString * const CNLabelContactRelationYoungerCousinFathersSistersDaughter = @"_$!<YoungerCousinFathersSistersDaughter>!$_";
NSString * const CNLabelContactRelationYoungerCousinFathersSistersSon = @"_$!<YoungerCousinFathersSistersSon>!$_";
NSString * const CNLabelContactRelationYoungerCousinMothersBrothersDaughter = @"_$!<YoungerCousinMothersBrothersDaughter>!$_";
NSString * const CNLabelContactRelationYoungerCousinMothersBrothersSon = @"_$!<YoungerCousinMothersBrothersSon>!$_";
NSString * const CNLabelContactRelationYoungerCousinMothersSiblingsDaughterOrFathersSistersDaughter = @"_$!<YoungerCousinMothersSiblingsDaughterOrFathersSistersDaughter>!$_";
NSString * const CNLabelContactRelationYoungerCousinMothersSiblingsSonOrFathersSistersSon = @"_$!<YoungerCousinMothersSiblingsSonOrFathersSistersSon>!$_";
NSString * const CNLabelContactRelationYoungerCousinMothersSistersDaughter = @"_$!<YoungerCousinMothersSistersDaughter>!$_";
NSString * const CNLabelContactRelationYoungerCousinMothersSistersSon = @"_$!<YoungerCousinMothersSistersSon>!$_";
NSString * const CNLabelContactRelationYoungerCousinParentsSiblingsDaughter = @"_$!<YoungerCousinParentsSiblingsDaughter>!$_";
NSString * const CNLabelContactRelationYoungerCousinParentsSiblingsSon = @"_$!<YoungerCousinParentsSiblingsSon>!$_";
NSString * const CNLabelContactRelationGrandaunt = @"_$!<Grandaunt>!$_";
NSString * const CNLabelContactRelationGrandchild = @"_$!<Grandchild>!$_";
NSString * const CNLabelContactRelationGrandchildOrSiblingsChild = @"_$!<GrandchildOrSiblingsChild>!$_";
NSString * const CNLabelContactRelationGranddaughter = @"_$!<Granddaughter>!$_";
NSString * const CNLabelContactRelationGranddaughterDaughtersDaughter = @"_$!<GranddaughterDaughtersDaughter>!$_";
NSString * const CNLabelContactRelationGranddaughterOrNiece = @"_$!<GranddaughterOrNiece>!$_";
NSString * const CNLabelContactRelationGranddaughterSonsDaughter = @"_$!<GranddaughterSonsDaughter>!$_";
NSString * const CNLabelContactRelationGrandfather = @"_$!<Grandfather>!$_";
NSString * const CNLabelContactRelationGrandfatherFathersFather = @"_$!<GrandfatherFathersFather>!$_";
NSString * const CNLabelContactRelationGrandfatherMothersFather = @"_$!<GrandfatherMothersFather>!$_";
NSString * const CNLabelContactRelationGrandmother = @"_$!<Grandmother>!$_";
NSString * const CNLabelContactRelationGrandmotherFathersMother = @"_$!<GrandmotherFathersMother>!$_";
NSString * const CNLabelContactRelationGrandmotherMothersMother = @"_$!<GrandmotherMothersMother>!$_";
NSString * const CNLabelContactRelationGrandnephew = @"_$!<Grandnephew>!$_";
NSString * const CNLabelContactRelationGrandnephewBrothersGrandson = @"_$!<GrandnephewBrothersGrandson>!$_";
NSString * const CNLabelContactRelationGrandnephewSistersGrandson = @"_$!<GrandnephewSistersGrandson>!$_";
NSString * const CNLabelContactRelationGrandniece = @"_$!<Grandniece>!$_";
NSString * const CNLabelContactRelationGrandnieceBrothersGranddaughter = @"_$!<GrandnieceBrothersGranddaughter>!$_";
NSString * const CNLabelContactRelationGrandnieceSistersGranddaughter = @"_$!<GrandnieceSistersGranddaughter>!$_";
NSString * const CNLabelContactRelationGrandparent = @"_$!<Grandparent>!$_";
NSString * const CNLabelContactRelationGrandson = @"_$!<Grandson>!$_";
NSString * const CNLabelContactRelationGrandsonDaughtersSon = @"_$!<GrandsonDaughtersSon>!$_";
NSString * const CNLabelContactRelationGrandsonOrNephew = @"_$!<GrandsonOrNephew>!$_";
NSString * const CNLabelContactRelationGrandsonSonsSon = @"_$!<GrandsonSonsSon>!$_";
NSString * const CNLabelContactRelationGranduncle = @"_$!<Granduncle>!$_";
NSString * const CNLabelContactRelationGreatGrandchild = @"_$!<GreatGrandchild>!$_";
NSString * const CNLabelContactRelationGreatGrandchildOrSiblingsGrandchild = @"_$!<GreatGrandchildOrSiblingsGrandchild>!$_";
NSString * const CNLabelContactRelationGreatGranddaughter = @"_$!<GreatGranddaughter>!$_";
NSString * const CNLabelContactRelationGreatGrandfather = @"_$!<GreatGrandfather>!$_";
NSString * const CNLabelContactRelationGreatGrandmother = @"_$!<GreatGrandmother>!$_";
NSString * const CNLabelContactRelationGreatGrandparent = @"_$!<GreatGrandparent>!$_";
NSString * const CNLabelContactRelationGreatGrandson = @"_$!<GreatGrandson>!$_";
NSString * const CNLabelContactRelationBrotherInLaw = @"_$!<BrotherInLaw>!$_";
NSString * const CNLabelContactRelationBrotherInLawElderSistersHusband = @"_$!<BrotherInLawElderSistersHusband>!$_";
NSString * const CNLabelContactRelationBrotherInLawHusbandsBrother = @"_$!<BrotherInLawHusbandsBrother>!$_";
NSString * const CNLabelContactRelationBrotherInLawHusbandsSistersHusband = @"_$!<BrotherInLawHusbandsSistersHusband>!$_";
NSString * const CNLabelContactRelationBrotherInLawSistersHusband = @"_$!<BrotherInLawSistersHusband>!$_";
NSString * const CNLabelContactRelationBrotherInLawSpousesBrother = @"_$!<BrotherInLawSpousesBrother>!$_";
NSString * const CNLabelContactRelationBrotherInLawWifesBrother = @"_$!<BrotherInLawWifesBrother>!$_";
NSString * const CNLabelContactRelationBrotherInLawWifesSistersHusband = @"_$!<BrotherInLawWifesSistersHusband>!$_";
NSString * const CNLabelContactRelationBrotherInLawYoungerSistersHusband = @"_$!<BrotherInLawYoungerSistersHusband>!$_";
NSString * const CNLabelContactRelationChildInLaw = @"_$!<ChildInLaw>!$_";
NSString * const CNLabelContactRelationCoBrotherInLaw = @"_$!<CoBrotherInLaw>!$_";
NSString * const CNLabelContactRelationCoFatherInLaw = @"_$!<CoFatherInLaw>!$_";
NSString * const CNLabelContactRelationCoMotherInLaw = @"_$!<CoMotherInLaw>!$_";
NSString * const CNLabelContactRelationCoParentInLaw = @"_$!<CoParentInLaw>!$_";
NSString * const CNLabelContactRelationCoSiblingInLaw = @"_$!<CoSiblingInLaw>!$_";
NSString * const CNLabelContactRelationCoSisterInLaw = @"_$!<CoSisterInLaw>!$_";
NSString * const CNLabelContactRelationDaughterInLaw = @"_$!<DaughterInLaw>!$_";
NSString * const CNLabelContactRelationDaughterInLawOrSisterInLaw = @"_$!<DaughterInLawOrSisterInLaw>!$_";
NSString * const CNLabelContactRelationDaughterInLawOrStepdaughter = @"_$!<DaughterInLawOrStepdaughter>!$_";
NSString * const CNLabelContactRelationElderBrotherInLaw = @"_$!<ElderBrotherInLaw>!$_";
NSString * const CNLabelContactRelationElderSiblingInLaw = @"_$!<ElderSiblingInLaw>!$_";
NSString * const CNLabelContactRelationElderSisterInLaw = @"_$!<ElderSisterInLaw>!$_";
NSString * const CNLabelContactRelationFatherInLaw = @"_$!<FatherInLaw>!$_";
NSString * const CNLabelContactRelationFatherInLawHusbandsFather = @"_$!<FatherInLawHusbandsFather>!$_";
NSString * const CNLabelContactRelationFatherInLawOrStepfather = @"_$!<FatherInLawOrStepfather>!$_";
NSString * const CNLabelContactRelationFatherInLawWifesFather = @"_$!<FatherInLawWifesFather>!$_";
NSString * const CNLabelContactRelationMotherInLaw = @"_$!<MotherInLaw>!$_";
NSString * const CNLabelContactRelationMotherInLawHusbandsMother = @"_$!<MotherInLawHusbandsMother>!$_";
NSString * const CNLabelContactRelationMotherInLawOrStepmother = @"_$!<MotherInLawOrStepmother>!$_";
NSString * const CNLabelContactRelationMotherInLawWifesMother = @"_$!<MotherInLawWifesMother>!$_";
NSString * const CNLabelContactRelationParentInLaw = @"_$!<ParentInLaw>!$_";
NSString * const CNLabelContactRelationSiblingInLaw = @"_$!<SiblingInLaw>!$_";
NSString * const CNLabelContactRelationSisterInLaw = @"_$!<SisterInLaw>!$_";
NSString * const CNLabelContactRelationSisterInLawBrothersWife = @"_$!<SisterInLawBrothersWife>!$_";
NSString * const CNLabelContactRelationSisterInLawElderBrothersWife = @"_$!<SisterInLawElderBrothersWife>!$_";
NSString * const CNLabelContactRelationSisterInLawHusbandsBrothersWife = @"_$!<SisterInLawHusbandsBrothersWife>!$_";
NSString * const CNLabelContactRelationSisterInLawHusbandsSister = @"_$!<SisterInLawHusbandsSister>!$_";
NSString * const CNLabelContactRelationSisterInLawSpousesSister = @"_$!<SisterInLawSpousesSister>!$_";
NSString * const CNLabelContactRelationSisterInLawWifesBrothersWife = @"_$!<SisterInLawWifesBrothersWife>!$_";
NSString * const CNLabelContactRelationSisterInLawWifesSister = @"_$!<SisterInLawWifesSister>!$_";
NSString * const CNLabelContactRelationSisterInLawYoungerBrothersWife = @"_$!<SisterInLawYoungerBrothersWife>!$_";
NSString * const CNLabelContactRelationSonInLaw = @"_$!<SonInLaw>!$_";
NSString * const CNLabelContactRelationSonInLawOrBrotherInLaw = @"_$!<SonInLawOrBrotherInLaw>!$_";
NSString * const CNLabelContactRelationSonInLawOrStepson = @"_$!<SonInLawOrStepson>!$_";
NSString * const CNLabelContactRelationYoungerBrotherInLaw = @"_$!<YoungerBrotherInLaw>!$_";
NSString * const CNLabelContactRelationYoungerSiblingInLaw = @"_$!<YoungerSiblingInLaw>!$_";
NSString * const CNLabelContactRelationYoungerSisterInLaw = @"_$!<YoungerSisterInLaw>!$_";
NSString * const CNLabelContactRelationAunt = @"_$!<Aunt>!$_";
NSString * const CNLabelContactRelationAuntFathersBrothersWife = @"_$!<AuntFathersBrothersWife>!$_";
NSString * const CNLabelContactRelationAuntFathersElderBrothersWife = @"_$!<AuntFathersElderBrothersWife>!$_";
NSString * const CNLabelContactRelationAuntFathersElderSister = @"_$!<AuntFathersElderSister>!$_";
NSString * const CNLabelContactRelationAuntFathersSister = @"_$!<AuntFathersSister>!$_";
NSString * const CNLabelContactRelationAuntFathersYoungerBrothersWife = @"_$!<AuntFathersYoungerBrothersWife>!$_";
NSString * const CNLabelContactRelationAuntFathersYoungerSister = @"_$!<AuntFathersYoungerSister>!$_";
NSString * const CNLabelContactRelationAuntMothersBrothersWife = @"_$!<AuntMothersBrothersWife>!$_";
NSString * const CNLabelContactRelationAuntMothersElderSister = @"_$!<AuntMothersElderSister>!$_";
NSString * const CNLabelContactRelationAuntMothersSister = @"_$!<AuntMothersSister>!$_";
NSString * const CNLabelContactRelationAuntMothersYoungerSister = @"_$!<AuntMothersYoungerSister>!$_";
NSString * const CNLabelContactRelationAuntParentsElderSister = @"_$!<AuntParentsElderSister>!$_";
NSString * const CNLabelContactRelationAuntParentsSister = @"_$!<AuntParentsSister>!$_";
NSString * const CNLabelContactRelationAuntParentsYoungerSister = @"_$!<AuntParentsYoungerSister>!$_";
NSString * const CNLabelContactRelationNephew = @"_$!<Nephew>!$_";
NSString * const CNLabelContactRelationNephewBrothersSon = @"_$!<NephewBrothersSon>!$_";
NSString * const CNLabelContactRelationNephewBrothersSonOrHusbandsSiblingsSon = @"_$!<NephewBrothersSonOrHusbandsSiblingsSon>!$_";
NSString * const CNLabelContactRelationNephewOrCousin = @"_$!<NephewOrCousin>!$_";
NSString * const CNLabelContactRelationNephewSistersSon = @"_$!<NephewSistersSon>!$_";
NSString * const CNLabelContactRelationNephewSistersSonOrWifesSiblingsSon = @"_$!<NephewSistersSonOrWifesSiblingsSon>!$_";
NSString * const CNLabelContactRelationNiece = @"_$!<Niece>!$_";
NSString * const CNLabelContactRelationNieceBrothersDaughter = @"_$!<NieceBrothersDaughter>!$_";
NSString * const CNLabelContactRelationNieceBrothersDaughterOrHusbandsSiblingsDaughter = @"_$!<NieceBrothersDaughterOrHusbandsSiblingsDaughter>!$_";
NSString * const CNLabelContactRelationNieceOrCousin = @"_$!<NieceOrCousin>!$_";
NSString * const CNLabelContactRelationNieceSistersDaughter = @"_$!<NieceSistersDaughter>!$_";
NSString * const CNLabelContactRelationNieceSistersDaughterOrWifesSiblingsDaughter = @"_$!<NieceSistersDaughterOrWifesSiblingsDaughter>!$_";
NSString * const CNLabelContactRelationParentsElderSibling = @"_$!<ParentsElderSibling>!$_";
NSString * const CNLabelContactRelationParentsSibling = @"_$!<ParentsSibling>!$_";
NSString * const CNLabelContactRelationParentsSiblingFathersElderSibling = @"_$!<ParentsSiblingFathersElderSibling>!$_";
NSString * const CNLabelContactRelationParentsSiblingFathersSibling = @"_$!<ParentsSiblingFathersSibling>!$_";
NSString * const CNLabelContactRelationParentsSiblingFathersYoungerSibling = @"_$!<ParentsSiblingFathersYoungerSibling>!$_";
NSString * const CNLabelContactRelationParentsSiblingMothersElderSibling = @"_$!<ParentsSiblingMothersElderSibling>!$_";
NSString * const CNLabelContactRelationParentsSiblingMothersSibling = @"_$!<ParentsSiblingMothersSibling>!$_";
NSString * const CNLabelContactRelationParentsSiblingMothersYoungerSibling = @"_$!<ParentsSiblingMothersYoungerSibling>!$_";
NSString * const CNLabelContactRelationParentsYoungerSibling = @"_$!<ParentsYoungerSibling>!$_";
NSString * const CNLabelContactRelationUncle = @"_$!<Uncle>!$_";
NSString * const CNLabelContactRelationUncleFathersBrother = @"_$!<UncleFathersBrother>!$_";
NSString * const CNLabelContactRelationUncleFathersElderBrother = @"_$!<UncleFathersElderBrother>!$_";
NSString * const CNLabelContactRelationUncleFathersElderSistersHusband = @"_$!<UncleFathersElderSistersHusband>!$_";
NSString * const CNLabelContactRelationUncleFathersSistersHusband = @"_$!<UncleFathersSistersHusband>!$_";
NSString * const CNLabelContactRelationUncleFathersYoungerBrother = @"_$!<UncleFathersYoungerBrother>!$_";
NSString * const CNLabelContactRelationUncleFathersYoungerSistersHusband = @"_$!<UncleFathersYoungerSistersHusband>!$_";
NSString * const CNLabelContactRelationUncleMothersBrother = @"_$!<UncleMothersBrother>!$_";
NSString * const CNLabelContactRelationUncleMothersElderBrother = @"_$!<UncleMothersElderBrother>!$_";
NSString * const CNLabelContactRelationUncleMothersSistersHusband = @"_$!<UncleMothersSistersHusband>!$_";
NSString * const CNLabelContactRelationUncleMothersYoungerBrother = @"_$!<UncleMothersYoungerBrother>!$_";
NSString * const CNLabelContactRelationUncleParentsBrother = @"_$!<UncleParentsBrother>!$_";
NSString * const CNLabelContactRelationUncleParentsElderBrother = @"_$!<UncleParentsElderBrother>!$_";
NSString * const CNLabelContactRelationUncleParentsYoungerBrother = @"_$!<UncleParentsYoungerBrother>!$_";
NSString * const CNLabelContactRelationAssistant = @"_$!<Assistant>!$_";
NSString * const CNLabelContactRelationBoyfriend = @"_$!<Boyfriend>!$_";
NSString * const CNLabelContactRelationBrother = @"_$!<Brother>!$_";
NSString * const CNLabelContactRelationChild = @"_$!<Child>!$_";
NSString * const CNLabelContactRelationColleague = @"_$!<Colleague>!$_";
NSString * const CNLabelContactRelationDaughter = @"_$!<Daughter>!$_";
NSString * const CNLabelContactRelationElderBrother = @"_$!<ElderBrother>!$_";
NSString * const CNLabelContactRelationElderSibling = @"_$!<ElderSibling>!$_";
NSString * const CNLabelContactRelationElderSister = @"_$!<ElderSister>!$_";
NSString * const CNLabelContactRelationEldestBrother = @"_$!<EldestBrother>!$_";
NSString * const CNLabelContactRelationEldestSister = @"_$!<EldestSister>!$_";
NSString * const CNLabelContactRelationFather = @"_$!<Father>!$_";
NSString * const CNLabelContactRelationFemaleCousin = @"_$!<FemaleCousin>!$_";
NSString * const CNLabelContactRelationFemaleFriend = @"_$!<FemaleFriend>!$_";
NSString * const CNLabelContactRelationFemalePartner = @"_$!<FemalePartner>!$_";
NSString * const CNLabelContactRelationFriend = @"_$!<Friend>!$_";
NSString * const CNLabelContactRelationGirlfriend = @"_$!<Girlfriend>!$_";
NSString * const CNLabelContactRelationGirlfriendOrBoyfriend = @"_$!<GirlfriendOrBoyfriend>!$_";
NSString * const CNLabelContactRelationHusband = @"_$!<Husband>!$_";
NSString * const CNLabelContactRelationMaleCousin = @"_$!<MaleCousin>!$_";
NSString * const CNLabelContactRelationMaleFriend = @"_$!<MaleFriend>!$_";
NSString * const CNLabelContactRelationMalePartner = @"_$!<MalePartner>!$_";
NSString * const CNLabelContactRelationManager = @"_$!<Manager>!$_";
NSString * const CNLabelContactRelationMother = @"_$!<Mother>!$_";
NSString * const CNLabelContactRelationParent = @"_$!<Parent>!$_";
NSString * const CNLabelContactRelationPartner = @"_$!<Partner>!$_";
NSString * const CNLabelContactRelationSibling = @"_$!<Sibling>!$_";
NSString * const CNLabelContactRelationSiblingsChild = @"_$!<SiblingsChild>!$_";
NSString * const CNLabelContactRelationSister = @"_$!<Sister>!$_";
NSString * const CNLabelContactRelationSon = @"_$!<Son>!$_";
NSString * const CNLabelContactRelationSpouse = @"_$!<Spouse>!$_";
NSString * const CNLabelContactRelationStepbrother = @"_$!<Stepbrother>!$_";
NSString * const CNLabelContactRelationStepchild = @"_$!<Stepchild>!$_";
NSString * const CNLabelContactRelationStepdaughter = @"_$!<Stepdaughter>!$_";
NSString * const CNLabelContactRelationStepfather = @"_$!<Stepfather>!$_";
NSString * const CNLabelContactRelationStepmother = @"_$!<Stepmother>!$_";
NSString * const CNLabelContactRelationStepparent = @"_$!<Stepparent>!$_";
NSString * const CNLabelContactRelationStepsister = @"_$!<Stepsister>!$_";
NSString * const CNLabelContactRelationStepson = @"_$!<Stepson>!$_";
NSString * const CNLabelContactRelationTeacher = @"_$!<Teacher>!$_";
NSString * const CNLabelContactRelationWife = @"_$!<Wife>!$_";
NSString * const CNLabelContactRelationYoungerBrother = @"_$!<YoungerBrother>!$_";
NSString * const CNLabelContactRelationYoungerSibling = @"_$!<YoungerSibling>!$_";
NSString * const CNLabelContactRelationYoungerSister = @"_$!<YoungerSister>!$_";
NSString * const CNLabelContactRelationYoungestBrother = @"_$!<YoungestBrother>!$_";
NSString * const CNLabelContactRelationYoungestSister = @"_$!<YoungestSister>!$_";

// 64-bit only, like CNLabeledValue: the instance variables are declared in the @implementation. The 32-bit slice keeps the
// forwarding stub.
#if __LP64__

static BOOL sameString(NSString *a, NSString *b)
{
	return a == b || [a isEqualToString:b];
}

@implementation CNContactRelation {
	NSString *_name;
}

@synthesize name = _name;

+ (instancetype)contactRelationWithName:(NSString *)name
{
	return [[[self alloc] initWithName:name] autorelease];
}

- (instancetype)initWithName:(NSString *)name
{
	if ((self = [super init]))
	{
		_name = [name copy];
	}
	return self;
}

- (instancetype)init
{
	return [super init];
}

- (void)dealloc
{
	[_name release];
	[super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
	return [self retain];
}

- (BOOL)isEqual:(id)object
{
	if (object == self)
		return YES;
	if (![object isKindOfClass:[CNContactRelation class]])
		return NO;
	CNContactRelation *other = object;
	return sameString(_name, other->_name);
}

- (NSUInteger)hash
{
	return [_name hash];
}

- (NSString *)description
{
	return [NSString stringWithFormat:@"<%@: %p: name=%@>", [self class], self, _name];
}

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_name forKey:@"_name"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSString *name = [coder decodeObjectOfClass:[NSString class] forKey:@"_name"];
	// The decoder does not check the class of every plain value.
	if ((name != nil && ![name isKindOfClass:[NSString class]]))
	{
		[self release];
		return nil;
	}
	return [self initWithName:name];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

#else

// The properties and methods of the public header have no implementation in the 32-bit stub.
#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#pragma clang diagnostic ignored "-Wincomplete-implementation"
#pragma clang diagnostic ignored "-Wprotocol"

@implementation CNContactRelation

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

#endif
