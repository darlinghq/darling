/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#import <AppKit/NSAccessibilityElement.h>
#import <Foundation/Foundation.h>
#import <dispatch/dispatch.h>

@interface AXPTranslationObject : NSObject <NSSecureCoding>
@property (copy) NSString *bridgeDelegateToken;
@property (strong) id objectID;
@property (strong) id rawElementData;
@property int32_t pid;
@property BOOL isApplicationElement;
@property BOOL didPopuldateAppInfo;
@end

static NSSet *translationValueClasses(void)
{
	static NSSet *classes;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		classes = [NSSet setWithArray:@[[NSArray class], [NSDictionary class], [NSData class],
			[NSDate class], [NSNumber class], [NSString class], [NSUUID class],
			[NSNull class], [NSError class], [AXPTranslationObject class]]];
	});
	return classes;
}

@implementation AXPTranslationObject
+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	self = [super init];
	if (self) {
		_bridgeDelegateToken = [[coder decodeObjectOfClass:[NSString class] forKey:@"bridgeDelegateToken"] copy];
		_objectID = [coder decodeObjectOfClasses:translationValueClasses() forKey:@"objectID"];
		_rawElementData = [coder decodeObjectOfClasses:translationValueClasses() forKey:@"rawElementData"];
		_pid = [coder decodeInt32ForKey:@"pid"];
		_isApplicationElement = [coder decodeBoolForKey:@"isApplicationElement"];
		_didPopuldateAppInfo = [coder decodeBoolForKey:@"didPopuldateAppInfo"];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:self.bridgeDelegateToken forKey:@"bridgeDelegateToken"];
	[coder encodeObject:self.objectID forKey:@"objectID"];
	[coder encodeObject:self.rawElementData forKey:@"rawElementData"];
	[coder encodeInt32:self.pid forKey:@"pid"];
	[coder encodeBool:self.isApplicationElement forKey:@"isApplicationElement"];
	[coder encodeBool:self.didPopuldateAppInfo forKey:@"didPopuldateAppInfo"];
}
@end

enum { AXPRequestFrontmostApplication = 4 };

@interface AXPTranslatorRequest : NSObject <NSSecureCoding>
@property (strong) AXPTranslationObject *translation;
@property (copy) NSDictionary *parameters;
@property int64_t requestType;
@property int64_t actionType;
@property int64_t attributeType;
@property int64_t clientType;
@end

@implementation AXPTranslatorRequest
+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	self = [super init];
	if (self) {
		_translation = [coder decodeObjectOfClass:[AXPTranslationObject class] forKey:@"translation"];
		id parameters = [coder decodeObjectOfClasses:translationValueClasses() forKey:@"parameters"];
		if ([parameters isKindOfClass:[NSDictionary class]])
			_parameters = [parameters copy];
		_requestType = [coder decodeInt64ForKey:@"requestType"];
		_actionType = [coder decodeInt64ForKey:@"actionType"];
		_attributeType = [coder decodeInt64ForKey:@"attributeType"];
		_clientType = [coder decodeInt64ForKey:@"clientType"];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:self.translation forKey:@"translation"];
	[coder encodeObject:self.parameters forKey:@"parameters"];
	[coder encodeInt64:self.requestType forKey:@"requestType"];
	[coder encodeInt64:self.actionType forKey:@"actionType"];
	[coder encodeInt64:self.attributeType forKey:@"attributeType"];
	[coder encodeInt64:self.clientType forKey:@"clientType"];
}
@end

@interface AXPTranslatorResponse : NSObject <NSSecureCoding>
@property (strong) id resultData;
@property (strong) AXPTranslationObject *associatedTranslationObject;
@property (strong) id associatedNotificationObject;
@property (strong) NSError *error;
@property int64_t associatedRequestType;
@property int64_t attribute;
@property int64_t notification;
+ (instancetype)emptyResponse;
@end

@implementation AXPTranslatorResponse
+ (BOOL)supportsSecureCoding { return YES; }
+ (instancetype)emptyResponse { return [[self alloc] init]; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	self = [super init];
	if (self) {
		_resultData = [coder decodeObjectOfClasses:translationValueClasses() forKey:@"resultData"];
		_associatedTranslationObject = [coder decodeObjectOfClass:[AXPTranslationObject class]
			forKey:@"associatedTranslationObject"];
		_associatedNotificationObject = [coder decodeObjectOfClasses:translationValueClasses()
			forKey:@"associatedNotificationObject"];
		_error = [coder decodeObjectOfClass:[NSError class] forKey:@"error"];
		_associatedRequestType = [coder decodeInt64ForKey:@"associatedRequestType"];
		_attribute = [coder decodeInt64ForKey:@"attribute"];
		_notification = [coder decodeInt64ForKey:@"notification"];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:self.resultData forKey:@"resultData"];
	[coder encodeObject:self.associatedTranslationObject forKey:@"associatedTranslationObject"];
	[coder encodeObject:self.associatedNotificationObject forKey:@"associatedNotificationObject"];
	[coder encodeObject:self.error forKey:@"error"];
	[coder encodeInt64:self.associatedRequestType forKey:@"associatedRequestType"];
	[coder encodeInt64:self.attribute forKey:@"attribute"];
	[coder encodeInt64:self.notification forKey:@"notification"];
}
@end

@interface AXPMacPlatformElement : NSAccessibilityElement
@property (strong) AXPTranslationObject *translation;
@end

@implementation AXPMacPlatformElement
@end

typedef AXPTranslatorResponse *(^AXPBridgeCallback)(AXPTranslatorRequest *request);

@protocol AXPTranslationTokenDelegateHelper <NSObject>
- (AXPBridgeCallback)accessibilityTranslationDelegateBridgeCallbackWithToken:(NSString *)token;
@end

@interface AXPTranslator : NSObject
@property (weak) id<AXPTranslationTokenDelegateHelper> bridgeTokenDelegate;
+ (instancetype)sharedInstance;
- (AXPTranslationObject *)frontmostApplicationWithDisplayId:(uint32_t)display
	bridgeDelegateToken:(NSString *)token;
- (AXPMacPlatformElement *)macPlatformElementFromTranslation:(AXPTranslationObject *)translation;
@end

@implementation AXPTranslator
+ (instancetype)sharedInstance
{
	static AXPTranslator *translator;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ translator = [[AXPTranslator alloc] init]; });
	return translator;
}

- (AXPTranslationObject *)frontmostApplicationWithDisplayId:(uint32_t)display
	bridgeDelegateToken:(NSString *)token
{
	AXPBridgeCallback callback = [self.bridgeTokenDelegate accessibilityTranslationDelegateBridgeCallbackWithToken:token];
	if (!callback)
		return nil;

	AXPTranslatorRequest *request = [[AXPTranslatorRequest alloc] init];
	request.requestType = AXPRequestFrontmostApplication;
	request.parameters = @{@"displayId": @(display)};
	request.translation = [[AXPTranslationObject alloc] init];
	id result = callback(request).resultData;
	return [result isKindOfClass:[AXPTranslationObject class]] ? result : nil;
}

- (AXPMacPlatformElement *)macPlatformElementFromTranslation:(AXPTranslationObject *)translation
{
	if (!translation)
		return nil;

	AXPMacPlatformElement *element = [[AXPMacPlatformElement alloc] init];
	element.translation = translation;
	return element;
}
@end
