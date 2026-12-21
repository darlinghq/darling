/*
 This file is part of Darling.

 Copyright (C) 2020 Lubos Dolezel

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

#import <MobileAsset/MADownloadOptions.h>
#import <darling-stub-forwarding.h>

@implementation MADownloadOptions

@synthesize discretionary = _discretionary;
@synthesize allowsCellularAccess = _allowsCellularAccess;
@synthesize allowsExpensiveAccess = _allowsExpensiveAccess;
@synthesize timeoutIntervalForResource = _timeoutIntervalForResource;

- (instancetype)init
{
	self = [super init];
	if (self) {
		_discretionary = YES;
		_allowsCellularAccess = NO;
		_allowsExpensiveAccess = YES;
		_timeoutIntervalForResource = -1;
		_additionalServerParams = nil;
	}
	return self;
}

- (void)dealloc
{
	[_additionalServerParams release];
	_additionalServerParams = nil;
	[super dealloc];
}

- (NSMutableDictionary<NSString *, id> *)additionalServerParams
{
	NSMutableDictionary<NSString *, id> *params = nil;
	@synchronized (self) {
		params = [[_additionalServerParams retain] autorelease];
	}
	return params;
}

- (void)setAdditionalServerParams:(NSMutableDictionary<NSString *, id> *)additionalServerParams
{
	NSMutableDictionary<NSString *, id> *previous = nil;
	@synchronized (self) {
		if (_additionalServerParams != additionalServerParams) {
			previous = _additionalServerParams;
			_additionalServerParams = [additionalServerParams retain];
		}
	}
	[previous release];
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
