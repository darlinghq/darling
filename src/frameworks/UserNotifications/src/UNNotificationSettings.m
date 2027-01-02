/*
 This file is part of Darling.

 Copyright (C) 2021 Lubos Dolezel
 Copyright (C) 2026 Darling developers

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

#import <UserNotifications/UNNotificationSettings.h>

@implementation UNNotificationSettings

@synthesize authorizationStatus = _authorizationStatus;
@synthesize soundSetting = _soundSetting;
@synthesize badgeSetting = _badgeSetting;
@synthesize alertSetting = _alertSetting;
@synthesize notificationCenterSetting = _notificationCenterSetting;
@synthesize lockScreenSetting = _lockScreenSetting;
@synthesize carPlaySetting = _carPlaySetting;
@synthesize alertStyle = _alertStyle;
@synthesize showPreviewsSetting = _showPreviewsSetting;
@synthesize criticalAlertSetting = _criticalAlertSetting;
@synthesize providesAppNotificationSettings = _providesAppNotificationSettings;
@synthesize announcementSetting = _announcementSetting;
@synthesize timeSensitiveSetting = _timeSensitiveSetting;
@synthesize scheduledDeliverySetting = _scheduledDeliverySetting;
@synthesize directMessagesSetting = _directMessagesSetting;

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)init
{
    self = [super init];
    if (self) {
        _authorizationStatus = UNAuthorizationStatusAuthorized;
        _soundSetting = UNNotificationSettingEnabled;
        _badgeSetting = UNNotificationSettingEnabled;
        _alertSetting = UNNotificationSettingEnabled;
        _notificationCenterSetting = UNNotificationSettingEnabled;
        _lockScreenSetting = UNNotificationSettingEnabled;
        _carPlaySetting = UNNotificationSettingDisabled;
        _alertStyle = UNAlertStyleBanner;
        _showPreviewsSetting = UNShowPreviewsSettingAlways;
        _criticalAlertSetting = UNNotificationSettingDisabled;
        _providesAppNotificationSettings = NO;
        _announcementSetting = UNNotificationSettingDisabled;
        // QUIRK: -init leaves the macOS 12 settings at UNNotificationSettingNotSupported (0) on macOS, unlike the opt-in
        // settings above. Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2, probe un of round
        // r12b). Test: usernotifications_settings_macos12 (test_quirk_init_defaults)
        _timeSensitiveSetting = UNNotificationSettingNotSupported;
        _scheduledDeliverySetting = UNNotificationSettingNotSupported;
        _directMessagesSetting = UNNotificationSettingNotSupported;
    }
    return self;
}

- (id)copyWithZone:(NSZone *)zone
{
    UNNotificationSettings *copy = [[[self class] allocWithZone:zone] init];
    copy->_authorizationStatus = self.authorizationStatus;
    copy->_soundSetting = self.soundSetting;
    copy->_badgeSetting = self.badgeSetting;
    copy->_alertSetting = self.alertSetting;
    copy->_notificationCenterSetting = self.notificationCenterSetting;
    copy->_lockScreenSetting = self.lockScreenSetting;
    copy->_carPlaySetting = self.carPlaySetting;
    copy->_alertStyle = self.alertStyle;
    copy->_showPreviewsSetting = self.showPreviewsSetting;
    copy->_criticalAlertSetting = self.criticalAlertSetting;
    copy->_providesAppNotificationSettings = self.providesAppNotificationSettings;
    copy->_announcementSetting = self.announcementSetting;
    copy->_timeSensitiveSetting = self.timeSensitiveSetting;
    copy->_scheduledDeliverySetting = self.scheduledDeliverySetting;
    copy->_directMessagesSetting = self.directMessagesSetting;
    return copy;
}

// QUIRK: showPreviewsSetting is not compared. Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2).
// Test: usernotifications_settings_equality
- (BOOL)isEqual:(id)other
{
    if (self == other)
        return YES;
    if (![other isKindOfClass:[UNNotificationSettings class]])
        return NO;
    UNNotificationSettings *o = other;
    return _authorizationStatus == o->_authorizationStatus &&
        _soundSetting == o->_soundSetting &&
        _badgeSetting == o->_badgeSetting &&
        _alertSetting == o->_alertSetting &&
        _notificationCenterSetting == o->_notificationCenterSetting &&
        _lockScreenSetting == o->_lockScreenSetting &&
        _carPlaySetting == o->_carPlaySetting &&
        _alertStyle == o->_alertStyle &&
        _criticalAlertSetting == o->_criticalAlertSetting &&
        _providesAppNotificationSettings == o->_providesAppNotificationSettings &&
        _announcementSetting == o->_announcementSetting &&
        _timeSensitiveSetting == o->_timeSensitiveSetting &&
        _scheduledDeliverySetting == o->_scheduledDeliverySetting &&
        _directMessagesSetting == o->_directMessagesSetting;
}

- (NSUInteger)hash
{
    const NSInteger values[] = {
        _authorizationStatus,
        _soundSetting,
        _badgeSetting,
        _alertSetting,
        _notificationCenterSetting,
        _lockScreenSetting,
        _carPlaySetting,
        _alertStyle,
        _criticalAlertSetting,
        _providesAppNotificationSettings,
        _announcementSetting,
        _timeSensitiveSetting,
        _scheduledDeliverySetting,
        _directMessagesSetting,
    };
    NSUInteger hash = 0;
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); i++)
        hash = hash * 31 + (NSUInteger)values[i];
    return hash;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeInteger:_authorizationStatus forKey:@"authorizationStatus"];
    [coder encodeInteger:_soundSetting forKey:@"soundSetting"];
    [coder encodeInteger:_badgeSetting forKey:@"badgeSetting"];
    [coder encodeInteger:_alertSetting forKey:@"alertSetting"];
    [coder encodeInteger:_notificationCenterSetting forKey:@"notificationCenterSetting"];
    [coder encodeInteger:_lockScreenSetting forKey:@"lockScreenSetting"];
    [coder encodeInteger:_carPlaySetting forKey:@"carPlaySetting"];
    [coder encodeInteger:_alertStyle forKey:@"alertStyle"];
    [coder encodeInteger:_showPreviewsSetting forKey:@"showPreviewsSetting"];
    [coder encodeInteger:_criticalAlertSetting forKey:@"criticalAlertSetting"];
    [coder encodeBool:_providesAppNotificationSettings forKey:@"providesAppNotificationSettings"];
    [coder encodeInteger:_announcementSetting forKey:@"announcementSetting"];
    [coder encodeInteger:_timeSensitiveSetting forKey:@"timeSensitiveSetting"];
    [coder encodeInteger:_scheduledDeliverySetting forKey:@"scheduledDeliverySetting"];
    [coder encodeInteger:_directMessagesSetting forKey:@"directMessagesSetting"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    self = [super init];
    if (self) {
        _authorizationStatus = [coder decodeIntegerForKey:@"authorizationStatus"];
        _soundSetting = [coder decodeIntegerForKey:@"soundSetting"];
        _badgeSetting = [coder decodeIntegerForKey:@"badgeSetting"];
        _alertSetting = [coder decodeIntegerForKey:@"alertSetting"];
        _notificationCenterSetting = [coder decodeIntegerForKey:@"notificationCenterSetting"];
        _lockScreenSetting = [coder decodeIntegerForKey:@"lockScreenSetting"];
        _carPlaySetting = [coder decodeIntegerForKey:@"carPlaySetting"];
        _alertStyle = [coder decodeIntegerForKey:@"alertStyle"];
        _showPreviewsSetting = [coder decodeIntegerForKey:@"showPreviewsSetting"];
        _criticalAlertSetting = [coder decodeIntegerForKey:@"criticalAlertSetting"];
        _providesAppNotificationSettings = [coder decodeBoolForKey:@"providesAppNotificationSettings"];
        _announcementSetting = [coder decodeIntegerForKey:@"announcementSetting"];
        _timeSensitiveSetting = [coder decodeIntegerForKey:@"timeSensitiveSetting"];
        _scheduledDeliverySetting = [coder decodeIntegerForKey:@"scheduledDeliverySetting"];
        _directMessagesSetting = [coder decodeIntegerForKey:@"directMessagesSetting"];
    }
    return self;
}

@end
