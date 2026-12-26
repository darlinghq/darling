// Copyright (C) 2026 Lubos Dolezel
//
// Stands in for AppKit in accessibility_announcement.swift: Darling's AppKit has no assistive client to pass a
// notification to, so what is posted can only be seen by taking its place.
#import <Foundation/Foundation.h>

__attribute__((visibility("default"))) id NSApp;
id lastElement;
NSString *lastNotification;
NSDictionary *lastUserInfo;

__attribute__((visibility("default")))
void NSAccessibilityPostNotificationWithUserInfo(id element, NSString *notification, NSDictionary *userInfo)
{
    lastElement = element;
    lastNotification = [notification copy];
    lastUserInfo = [userInfo copy];
}

void setApplication(id application)
{
    NSApp = application;
}

// {element, name, userInfo} of the notification posted since the last call, or nil
NSArray *takeNotification(void)
{
    NSArray *result = lastNotification != nil ? @[lastElement, lastNotification, lastUserInfo] : nil;
    lastElement = nil;
    lastNotification = nil;
    lastUserInfo = nil;
    return [result retain];
}
