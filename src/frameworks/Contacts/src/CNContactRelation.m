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
