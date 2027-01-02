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

#import <Foundation/Foundation.h>

@class UIWindowScene;
@protocol SKOverlayDelegate;

typedef NS_ENUM(NSInteger, SKOverlayPosition) {
    SKOverlayPositionBottom = 0,
    SKOverlayPositionBottomRaised = 1,
};

@interface SKOverlayConfiguration : NSObject
@end

@interface SKOverlayAppConfiguration : SKOverlayConfiguration
@property (nonatomic, copy) NSString *appIdentifier;
@property (nonatomic) SKOverlayPosition position;
@property (nonatomic) BOOL userDismissible;
@property (nonatomic, copy) NSString *campaignToken;
@property (nonatomic, copy) NSString *providerToken;
- (instancetype)initWithAppIdentifier:(NSString *)appIdentifier position:(SKOverlayPosition)position;
- (void)setAdditionalValue:(id)value forKey:(NSString *)key;
- (id)additionalValueForKey:(NSString *)key;
@end

@interface SKOverlay : NSObject
@property (nonatomic, weak) id<SKOverlayDelegate> delegate;
@property (nonatomic, readonly) SKOverlayConfiguration *configuration;
- (instancetype)initWithConfiguration:(SKOverlayConfiguration *)configuration;
- (void)presentInScene:(UIWindowScene *)scene;
+ (void)dismissOverlayInScene:(UIWindowScene *)scene;
@end

@protocol SKOverlayDelegate <NSObject>
@optional
- (void)storeOverlay:(SKOverlay *)overlay didFailToLoadWithError:(NSError *)error;
@end
