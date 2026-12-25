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

#ifndef _METRICKIT_H_
#define _METRICKIT_H_

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@interface MXMetricPayload : NSObject <NSSecureCoding>
@property (readonly, strong) NSDate *timeStampBegin;
@property (readonly, strong) NSDate *timeStampEnd;
@property (readonly, strong) NSString *latestApplicationVersion;
@property (readonly) BOOL includesMultipleApplicationVersions;
- (NSData *)JSONRepresentation;
- (NSDictionary *)dictionaryRepresentation;
@end

@interface MXDiagnosticPayload : NSObject <NSSecureCoding>
@property (readonly, strong) NSDate *timeStampBegin;
@property (readonly, strong) NSDate *timeStampEnd;
- (NSData *)JSONRepresentation;
- (NSDictionary *)dictionaryRepresentation;
@end

@protocol MXMetricManagerSubscriber <NSObject>
@optional
- (void)didReceiveMetricPayloads:(NSArray<MXMetricPayload *> *)payloads;
- (void)didReceiveDiagnosticPayloads:(NSArray<MXDiagnosticPayload *> *)payloads;
@end

@interface MXMetricManager : NSObject
@property (class, readonly, strong) MXMetricManager *sharedManager;
@property (readonly, strong) NSArray<MXMetricPayload *> *pastPayloads;
@property (readonly, strong) NSArray<MXDiagnosticPayload *> *pastDiagnosticPayloads;
- (void)addSubscriber:(id<MXMetricManagerSubscriber>)subscriber;
- (void)removeSubscriber:(id<MXMetricManagerSubscriber>)subscriber;
@end

NS_ASSUME_NONNULL_END

#endif
