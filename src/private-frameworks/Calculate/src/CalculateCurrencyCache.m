/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 This program is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <Calculate/CalculateObjC.h>
#import "CalculateInternal.h"

// The state and the serializer property live here: Swift cannot import a protocol-qualified dispatch queue type
// from the public header.
@interface CalculateCurrencyCache () {
@protected
    unsigned long long _uuid;
    NSDate *_lastRefreshDate;
    double _refreshInterval, _timeout;
    NSDictionary *_currencyData;
    NSString *_currentCurrency;
    NSNumber *_currentRate;
    NSMutableString *_currentString;
    NSMutableDictionary *_mutableCurrencyCache;
    NSObject<OS_dispatch_queue> *_serializer;
    double _lastRefreshTimeInternal;
    NSLock *_lock;
}
@property (nonatomic, strong) NSObject<OS_dispatch_queue> *serializer;
@end

@implementation CalculateCurrencyCache

@synthesize serializer = _serializer, lastRefreshTimeInternal = _lastRefreshTimeInternal, lock = _lock;
@synthesize refreshInterval = _refreshInterval, uuid = _uuid, timeout = _timeout, currencyData = _currencyData;

+ (id)shared {
    static CalculateCurrencyCache *shared;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ shared = [[CalculateCurrencyCache alloc] init]; });
    return shared;
}

- (id)init {
    if ((self = [super init])) {
        _lock = [[NSLock alloc] init];
        _serializer = dispatch_queue_create("com.apple.calculate.currency-cache", DISPATCH_QUEUE_SERIAL);
    }
    return self;
}

// Explicit getter: the probed property has no backing-ivar attribute. GUESS: neither this getter nor the
// lastRefreshTimeInternal setter takes _lock; the lock is only stored for parity with the probed layout.
- (NSDate *)lastRefreshDate {
    return _lastRefreshDate;
}

- (BOOL)needsRefresh { CALC_UNIMPLEMENTED(); return NO; }
- (BOOL)refresh { CALC_UNIMPLEMENTED(); return NO; }
- (BOOL)refreshIfNeeded { CALC_UNIMPLEMENTED(); return NO; }
- (BOOL)refreshWithTimeOut:(float)timeout { CALC_UNIMPLEMENTED(); return NO; }
- (BOOL)updateCurrencyCacheWithData:(id)data { CALC_UNIMPLEMENTED(); return NO; }
- (id)_consumerSecret { CALC_UNIMPLEMENTED(); return nil; }
- (id)_consumerKey { CALC_UNIMPLEMENTED(); return nil; }
- (id)createCredential { CALC_UNIMPLEMENTED(); return nil; }
- (BOOL)_queue_refresh:(double)timeout { CALC_UNIMPLEMENTED(); return NO; }
- (BOOL)_queue_refresh { CALC_UNIMPLEMENTED(); return NO; }
- (BOOL)_needsRefresh { CALC_UNIMPLEMENTED(); return NO; }
- (void)_loadPersistedCurrencyCache { CALC_UNIMPLEMENTED(); }
- (void)_queue_persistCurrencyCache { CALC_UNIMPLEMENTED(); }
- (void)_reloadPersistedCurrencyCacheForTesting { CALC_UNIMPLEMENTED(); }

@end
