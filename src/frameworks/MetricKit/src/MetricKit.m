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

#import <MetricKit/MetricKit.h>

// Nothing collects metrics or diagnostics for the system to deliver, so subscribers never receive a payload and there
// are no past payloads.

@implementation MXMetricPayload

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [super init];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
}

- (NSDictionary *)dictionaryRepresentation
{
	return @{};
}

- (NSData *)JSONRepresentation
{
	return [NSJSONSerialization dataWithJSONObject: [self dictionaryRepresentation] options: 0 error: NULL];
}

@end

@implementation MXDiagnosticPayload

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [super init];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
}

- (NSDictionary *)dictionaryRepresentation
{
	return @{};
}

- (NSData *)JSONRepresentation
{
	return [NSJSONSerialization dataWithJSONObject: [self dictionaryRepresentation] options: 0 error: NULL];
}

@end

@implementation MXMetricManager {
	NSHashTable *_subscribers;
}

+ (MXMetricManager *)sharedManager
{
	static MXMetricManager *shared;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		shared = [MXMetricManager new];
	});
	return shared;
}

- (instancetype)init
{
	if (!(self = [super init]))
		return nil;
	_subscribers = [NSHashTable hashTableWithOptions: NSPointerFunctionsStrongMemory | NSPointerFunctionsObjectPointerPersonality];
	return self;
}

- (NSArray<MXMetricPayload *> *)pastPayloads
{
	return @[];
}

- (NSArray<MXDiagnosticPayload *> *)pastDiagnosticPayloads
{
	return @[];
}

- (void)addSubscriber:(id<MXMetricManagerSubscriber>)subscriber
{
	@synchronized (self) {
		[_subscribers addObject: subscriber];
	}
}

- (void)removeSubscriber:(id<MXMetricManagerSubscriber>)subscriber
{
	@synchronized (self) {
		[_subscribers removeObject: subscriber];
	}
}

@end
