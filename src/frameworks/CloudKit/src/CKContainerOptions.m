/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <CloudKit/CKContainerOptions.h>
#import <darling-stub-forwarding.h>

@implementation CKContainerOptions

@synthesize useZoneWidePCS = _useZoneWidePCS;
@synthesize maintainRecordUploadOrder = _maintainRecordUploadOrder;
@synthesize fetchChangesForMergeableValues = _fetchChangesForMergeableValues;

- (id)copyWithZone:(NSZone *)zone
{
    CKContainerOptions *copy = [[[self class] allocWithZone:zone] init];
    if (copy != nil) {
        copy->_useZoneWidePCS = _useZoneWidePCS;
        copy->_maintainRecordUploadOrder = _maintainRecordUploadOrder;
        copy->_fetchChangesForMergeableValues = _fetchChangesForMergeableValues;
    }
    return copy;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
