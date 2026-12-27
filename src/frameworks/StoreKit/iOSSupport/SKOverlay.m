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

// Darling has no App Store: nothing can be shown, so presenting an overlay or loading a product page fails.

#import <StoreKit/SKError.h>
#import <StoreKit/SKOverlay.h>
#import <StoreKit/SKStoreProductViewController.h>

static NSError *storeUnavailableError(void)
{
    return [NSError errorWithDomain:SKErrorDomain
                               code:SKErrorStoreProductNotAvailable
                           userInfo:@{NSLocalizedDescriptionKey: @"The App Store is not available."}];
}

@implementation SKOverlayConfiguration
@end

@implementation SKOverlayAppConfiguration {
    NSMutableDictionary *_additionalValues;
}

- (instancetype)initWithAppIdentifier:(NSString *)appIdentifier position:(SKOverlayPosition)position
{
    if ((self = [super init])) {
        _appIdentifier = [appIdentifier copy];
        _position = position;
        _userDismissible = YES;
        _additionalValues = [NSMutableDictionary new];
    }
    return self;
}

- (void)setAdditionalValue:(id)value forKey:(NSString *)key
{
    [_additionalValues setValue:value forKey:key];
}

- (id)additionalValueForKey:(NSString *)key
{
    return _additionalValues[key];
}

@end

@implementation SKOverlay

- (instancetype)initWithConfiguration:(SKOverlayConfiguration *)configuration
{
    if ((self = [super init])) {
        _configuration = configuration;
    }
    return self;
}

- (void)presentInScene:(UIWindowScene *)scene
{
    dispatch_async(dispatch_get_main_queue(), ^{
        if ([self.delegate respondsToSelector:@selector(storeOverlay:didFailToLoadWithError:)]) {
            [self.delegate storeOverlay:self didFailToLoadWithError:storeUnavailableError()];
        }
    });
}

+ (void)dismissOverlayInScene:(UIWindowScene *)scene
{
}

@end

@implementation SKStoreProductViewController

- (void)loadProductWithParameters:(NSDictionary<NSString *, id> *)parameters
                  completionBlock:(void (^)(BOOL, NSError *))block
{
    if (!block) {
        return;
    }
    dispatch_async(dispatch_get_main_queue(), ^{
        block(NO, storeUnavailableError());
    });
}

@end
