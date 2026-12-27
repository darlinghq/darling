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

#import <CoreLocation/CoreLocation.h>
#import <Intents/Intents.h>
#import <darling-stub-forwarding.h>

// The model objects keep what they are created with. Nothing consumes donations, relevant shortcuts or vocabulary
// (there is no Siri or Shortcuts service), so those calls succeed without any further effect.

// The identifiers are the names of the intent classes.
NSString * const INSendMessageIntentIdentifier = @"INSendMessageIntent";
NSString * const INSearchForMessagesIntentIdentifier = @"INSearchForMessagesIntent";
NSString * const INStartCallIntentIdentifier = @"INStartCallIntent";
NSString * const INStartAudioCallIntentIdentifier = @"INStartAudioCallIntent";
NSString * const INStartVideoCallIntentIdentifier = @"INStartVideoCallIntent";

NSString * const INIntentsServiceExtensionPointName = @"com.apple.intents-service";
NSString * const INIntentsUIServiceExtensionPointName = @"com.apple.intents-ui-service";

// Secure coding and copying of the model classes: every class lists the keys of its state, which are encoded and
// decoded through key-value coding (a readonly property is set through its instance variable).

static NSSet *codedClasses(void)
{
	static NSSet *classes;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		classes = [NSSet setWithObjects: [NSString class], [NSNumber class], [NSArray class], [NSDictionary class],
			[NSOrderedSet class], [NSDate class], [NSData class], [NSURL class], [NSUUID class],
			[NSPersonNameComponents class], [NSDateInterval class], [NSUserActivity class],
			[INSpeakableString class], [INPersonHandle class], [INImage class], [INFile class], [INPerson class],
			[INIntentDonationMetadata class], [INSendMessageIntentDonationMetadata class], [INIntent class],
			[INSendMessageAttachment class], [INSendMessageIntent class], [INCallRecordFilter class],
			[INCallRecord class], [INStartCallIntent class], [INIntentResponse class], [INShortcut class],
			[INRelevanceProvider class], [INDateRelevanceProvider class], [INRelevantShortcut class], [INMessage class],
			[INObject class], [INConfigureHomeIntent class], [INShowHomeIntent class],
			[INCreateTimerIntent class], [INShowPersonInteractionsIntent class],
			[NSDecimalNumber class], [INCurrencyAmount class], [INPriceRange class], [INMediaItem class],
			[INPlayMediaIntent class], [INPlayMediaIntentResponse class],
			[CLLocation class], [NSDateComponents class], [INRestaurant class], [INRestaurantGuest class],
			[INRestaurantGuestDisplayPreferences class], [INRestaurantOffer class], [INRestaurantReservationBooking class],
			[INRestaurantReservationUserBooking class], [INDefaultCardTemplate class],
			[CLPlacemark class], [INRequestRideIntent class], [INListRideOptionsIntent class],
			[INGetRideStatusIntent class], [INCancelRideIntent class], [INSendRideFeedbackIntent class],
			[INGetRideStatusIntentResponse class], [INReportIncidentIntent class], nil];
	});
	return classes;
}

@protocol INDarlingCodedKeys
+ (NSArray<NSString *> *)darlingCodedKeys;
@end

@interface NSObject (INDarlingCopy)
- (instancetype)initForCopy;
@end

static void encodeKeys(id object, NSCoder *coder)
{
	for (NSString *key in [(Class<INDarlingCodedKeys>) [object class] darlingCodedKeys])
		[coder encodeObject: [object valueForKey: key] forKey: key];
}

static id decodeKeys(id object, NSCoder *coder)
{
	for (NSString *key in [(Class<INDarlingCodedKeys>) [object class] darlingCodedKeys]) {
		id value = [coder decodeObjectOfClasses: codedClasses() forKey: key];
		if (value != nil)
			[object setValue: value forKey: key];
	}
	return object;
}

static id copyKeys(id object, NSZone *zone)
{
	id copy = [[[object class] allocWithZone: zone] initForCopy];
	for (NSString *key in [(Class<INDarlingCodedKeys>) [object class] darlingCodedKeys]) {
		id value = [object valueForKey: key];
		if (value != nil)
			[copy setValue: value forKey: key];
	}
	return copy;
}

@implementation NSObject (INDarlingCopy)
- (instancetype)initForCopy
{
	return [self init];
}
@end

#define IN_CODED(...) \
	IN_CODED_KEYS(__VA_ARGS__) \
	- (id)copyWithZone:(NSZone *)zone { return copyKeys(self, zone); }

// For the classes whose copy is the object itself.
#define IN_CODED_IMMUTABLE(...) \
	IN_CODED_KEYS(__VA_ARGS__) \
	- (id)copyWithZone:(NSZone *)zone { return self; }

#define IN_CODED_KEYS(...) \
	+ (BOOL)supportsSecureCoding { return YES; } \
	+ (NSArray<NSString *> *)darlingCodedKeys { return @[__VA_ARGS__]; } \
	- (instancetype)initWithCoder:(NSCoder *)coder { return decodeKeys([self initForCopy], coder); } \
	- (void)encodeWithCoder:(NSCoder *)coder { encodeKeys(self, coder); }

// The keys a subclass adds to its superclass's.
#define IN_MORE_KEYS(...) \
	+ (NSArray<NSString *> *)darlingCodedKeys { return [[super darlingCodedKeys] arrayByAddingObjectsFromArray: @[__VA_ARGS__]]; }

// The public init of most model classes is unavailable; copying and decoding start from a blank object.
#define IN_BLANK_INIT \
	- (instancetype)initForCopy { return [super init]; }

static BOOL sameOrEqual(id a, id b)
{
	return a == b || [a isEqual: b];
}

@implementation INSpeakableString
IN_CODED(@"vocabularyIdentifier", @"spokenPhrase", @"pronunciationHint")
IN_BLANK_INIT

- (instancetype)initWithVocabularyIdentifier:(NSString *)vocabularyIdentifier spokenPhrase:(NSString *)spokenPhrase pronunciationHint:(NSString *)pronunciationHint
{
	if (!(self = [super init]))
		return nil;
	_vocabularyIdentifier = [vocabularyIdentifier copy];
	_spokenPhrase = [spokenPhrase copy];
	_pronunciationHint = [pronunciationHint copy];
	return self;
}

- (instancetype)initWithSpokenPhrase:(NSString *)spokenPhrase
{
	return [self initWithVocabularyIdentifier: spokenPhrase spokenPhrase: spokenPhrase pronunciationHint: nil];
}

- (NSArray<id<INSpeakable>> *)alternativeSpeakableMatches
{
	return nil;
}

// Test: tests/src/intents-equality.m
- (BOOL)isEqual:(id)object
{
	if (![object isKindOfClass: [INSpeakableString class]])
		return NO;
	INSpeakableString *other = object;
	return sameOrEqual(self.vocabularyIdentifier, other.vocabularyIdentifier) && sameOrEqual(self.spokenPhrase, other.spokenPhrase)
		&& sameOrEqual(self.pronunciationHint, other.pronunciationHint);
}

- (NSUInteger)hash
{
	return self.vocabularyIdentifier.hash * 31 + self.spokenPhrase.hash;
}

@end

@implementation INPersonHandle
IN_CODED(@"value", @"type", @"label")
IN_BLANK_INIT

- (instancetype)initWithValue:(NSString *)value type:(INPersonHandleType)type
{
	return [self initWithValue: value type: type label: nil];
}

- (instancetype)initWithValue:(NSString *)value type:(INPersonHandleType)type label:(NSString *)label
{
	if (!(self = [super init]))
		return nil;
	_value = [value copy];
	_type = type;
	_label = [label copy];
	return self;
}

// The label doesn't count.
- (BOOL)isEqual:(id)object
{
	if (![object isKindOfClass: [INPersonHandle class]])
		return NO;
	INPersonHandle *other = object;
	return self.type == other.type && sameOrEqual(self.value, other.value);
}

- (NSUInteger)hash
{
	return self.value.hash * 31 + self.type;
}

@end

@interface INImage ()
@property (copy) NSString *name;
@property (copy) NSString *systemName;
@property (copy) NSData *imageData;
@property (copy) NSURL *URL;
@end

@implementation INImage
IN_CODED(@"name", @"systemName", @"imageData", @"URL")

+ (instancetype)imageNamed:(NSString *)name
{
	INImage *image = [self new];
	image.name = name;
	return image;
}

+ (instancetype)systemImageNamed:(NSString *)systemImageName
{
	INImage *image = [self new];
	image.systemName = systemImageName;
	return image;
}

+ (instancetype)imageWithImageData:(NSData *)imageData
{
	INImage *image = [self new];
	image.imageData = imageData;
	return image;
}

+ (instancetype)imageWithURL:(NSURL *)URL
{
	if (URL == nil)
		return nil;
	INImage *image = [self new];
	image.URL = URL;
	return image;
}

+ (instancetype)imageWithURL:(NSURL *)URL width:(double)width height:(double)height
{
	return [self imageWithURL: URL];
}

- (BOOL)isEqual:(id)object
{
	if (![object isKindOfClass: [INImage class]])
		return NO;
	INImage *other = object;
	return sameOrEqual(self.name, other.name) && sameOrEqual(self.systemName, other.systemName)
		&& sameOrEqual(self.imageData, other.imageData) && sameOrEqual(self.URL, other.URL);
}

- (NSUInteger)hash
{
	return self.name.hash ^ self.systemName.hash ^ self.imageData.hash ^ self.URL.hash;
}

@end

@implementation INObject

- (instancetype)initWithIdentifier:(NSString *)identifier displayString:(NSString *)displayString pronunciationHint:(NSString *)pronunciationHint
{
	if (!(self = [super init]))
		return nil;
	_identifier = [identifier copy];
	_displayString = [displayString copy];
	_pronunciationHint = [pronunciationHint copy];
	return self;
}

- (instancetype)initWithIdentifier:(NSString *)identifier displayString:(NSString *)displayString
{
	return [self initWithIdentifier: identifier displayString: displayString pronunciationHint: nil];
}

- (instancetype)initWithIdentifier:(NSString *)identifier displayString:(NSString *)displayString pronunciationHint:(NSString *)pronunciationHint subtitleString:(NSString *)subtitleString displayImage:(INImage *)displayImage
{
	if (!(self = [self initWithIdentifier: identifier displayString: displayString pronunciationHint: pronunciationHint]))
		return nil;
	_subtitleString = [subtitleString copy];
	_displayImage = displayImage;
	return self;
}

- (instancetype)initWithIdentifier:(NSString *)identifier displayString:(NSString *)displayString subtitleString:(NSString *)subtitleString displayImage:(INImage *)displayImage
{
	if (!(self = [self initWithIdentifier: identifier displayString: displayString pronunciationHint: nil]))
		return nil;
	_subtitleString = [subtitleString copy];
	_displayImage = displayImage;
	return self;
}

- (NSString *)spokenPhrase
{
	return self.displayString;
}

- (NSString *)vocabularyIdentifier
{
	return self.identifier;
}

+ (NSArray<NSString *> *)darlingCodedKeys
{
	return @[@"identifier", @"displayString", @"pronunciationHint", @"subtitleString", @"displayImage", @"alternativeSpeakableMatches"];
}

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if (!(self = [super init]))
		return nil;
	return decodeKeys(self, coder);
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	encodeKeys(self, coder);
}

// As on macOS, although some properties can change.
- (id)copyWithZone:(NSZone *)zone
{
	return self;
}

// As on macOS, the class and the alternative matches don't count.
- (BOOL)isEqual:(id)object
{
	if (self == object)
		return YES;
	if (![object isKindOfClass: [INObject class]])
		return NO;
	INObject *other = object;
	return sameOrEqual(self.identifier, other.identifier) && sameOrEqual(self.displayString, other.displayString)
		&& sameOrEqual(self.pronunciationHint, other.pronunciationHint) && sameOrEqual(self.subtitleString, other.subtitleString)
		&& sameOrEqual(self.displayImage, other.displayImage);
}

// Only what can't change, so that an object can stay in a set.
- (NSUInteger)hash
{
	return (self.identifier.hash * 31 + self.displayString.hash) * 31 + self.pronunciationHint.hash;
}

@end

@implementation INFile
IN_CODED(@"data", @"filename", @"typeIdentifier", @"fileURL")

@synthesize data = _data;

+ (INFile *)fileWithData:(NSData *)data filename:(NSString *)filename typeIdentifier:(NSString *)typeIdentifier
{
	INFile *file = [self new];
	file->_data = [data copy];
	file->_filename = [filename copy];
	file->_typeIdentifier = [typeIdentifier copy];
	return file;
}

+ (INFile *)fileWithFileURL:(NSURL *)fileURL filename:(NSString *)filename typeIdentifier:(NSString *)typeIdentifier
{
	INFile *file = [self new];
	file->_fileURL = fileURL;
	file->_filename = [filename ?: fileURL.lastPathComponent copy];
	file->_typeIdentifier = [typeIdentifier copy];
	return file;
}

- (NSData *)data
{
	if (_data == nil && _fileURL != nil)
		return [NSData dataWithContentsOfURL: _fileURL] ?: [NSData data];
	return _data ?: [NSData data];
}

// A file with a URL and one with that file's data are different. Copying a file with a URL loads its data.
- (BOOL)isEqual:(id)object
{
	if (![object isKindOfClass: [INFile class]])
		return NO;
	INFile *other = object;
	return sameOrEqual(_fileURL, other->_fileURL) && (_fileURL != nil || sameOrEqual(_data, other->_data))
		&& sameOrEqual(_filename, other->_filename) && sameOrEqual(_typeIdentifier, other->_typeIdentifier);
}

- (NSUInteger)hash
{
	return ((_fileURL != nil ? _fileURL.hash : _data.hash) * 31 + _filename.hash) * 31 + _typeIdentifier.hash;
}

@end

@implementation INPerson
IN_CODED(@"personHandle", @"nameComponents", @"displayName", @"image", @"contactIdentifier", @"customIdentifier",
	@"aliases", @"suggestionType", @"isMe")
IN_BLANK_INIT

- (instancetype)initWithPersonHandle:(INPersonHandle *)personHandle nameComponents:(NSPersonNameComponents *)nameComponents displayName:(NSString *)displayName image:(INImage *)image contactIdentifier:(NSString *)contactIdentifier customIdentifier:(NSString *)customIdentifier isMe:(BOOL)isMe suggestionType:(INPersonSuggestionType)suggestionType aliases:(NSArray<INPersonHandle *> *)aliases
{
	if (!(self = [super init]))
		return nil;
	_personHandle = [personHandle copy];
	_nameComponents = [nameComponents copy];
	// Without a display name, the documented fallback is the name formatted from its components, else the handle.
	if (displayName == nil && nameComponents != nil)
		displayName = [NSPersonNameComponentsFormatter localizedStringFromPersonNameComponents: nameComponents
			style: NSPersonNameComponentsFormatterStyleDefault options: 0];
	_displayName = [displayName ?: personHandle.value ?: @"" copy];
	_image = [image copy];
	_contactIdentifier = [contactIdentifier copy];
	_customIdentifier = [customIdentifier copy];
	_isMe = isMe;
	_suggestionType = suggestionType;
	_aliases = [aliases copy];
	return self;
}

- (instancetype)initWithPersonHandle:(INPersonHandle *)personHandle nameComponents:(NSPersonNameComponents *)nameComponents displayName:(NSString *)displayName image:(INImage *)image contactIdentifier:(NSString *)contactIdentifier customIdentifier:(NSString *)customIdentifier
{
	return [self initWithPersonHandle: personHandle nameComponents: nameComponents displayName: displayName image: image
		contactIdentifier: contactIdentifier customIdentifier: customIdentifier isMe: NO
		suggestionType: INPersonSuggestionTypeNone aliases: nil];
}

- (instancetype)initWithPersonHandle:(INPersonHandle *)personHandle nameComponents:(NSPersonNameComponents *)nameComponents displayName:(NSString *)displayName image:(INImage *)image contactIdentifier:(NSString *)contactIdentifier customIdentifier:(NSString *)customIdentifier isMe:(BOOL)isMe
{
	return [self initWithPersonHandle: personHandle nameComponents: nameComponents displayName: displayName image: image
		contactIdentifier: contactIdentifier customIdentifier: customIdentifier isMe: isMe
		suggestionType: INPersonSuggestionTypeNone aliases: nil];
}

- (instancetype)initWithPersonHandle:(INPersonHandle *)personHandle nameComponents:(NSPersonNameComponents *)nameComponents displayName:(NSString *)displayName image:(INImage *)image contactIdentifier:(NSString *)contactIdentifier customIdentifier:(NSString *)customIdentifier isMe:(BOOL)isMe suggestionType:(INPersonSuggestionType)suggestionType
{
	return [self initWithPersonHandle: personHandle nameComponents: nameComponents displayName: displayName image: image
		contactIdentifier: contactIdentifier customIdentifier: customIdentifier isMe: isMe
		suggestionType: suggestionType aliases: nil];
}

- (instancetype)initWithPersonHandle:(INPersonHandle *)personHandle nameComponents:(NSPersonNameComponents *)nameComponents displayName:(NSString *)displayName image:(INImage *)image contactIdentifier:(NSString *)contactIdentifier customIdentifier:(NSString *)customIdentifier aliases:(NSArray<INPersonHandle *> *)aliases suggestionType:(INPersonSuggestionType)suggestionType
{
	return [self initWithPersonHandle: personHandle nameComponents: nameComponents displayName: displayName image: image
		contactIdentifier: contactIdentifier customIdentifier: customIdentifier isMe: NO
		suggestionType: suggestionType aliases: aliases];
}

@end

@implementation INIntentDonationMetadata
IN_CODED()
@end

@implementation INSendMessageIntentDonationMetadata
IN_CODED(@"mentionsCurrentUser", @"replyToCurrentUser", @"notifyRecipientAnyway", @"recipientCount")
@end

@implementation INIntent {
	NSMutableDictionary<NSString *, INImage *> *_images;
}

+ (BOOL)supportsSecureCoding
{
	return YES;
}

+ (NSArray<NSString *> *)darlingCodedKeys
{
	return @[@"identifier", @"suggestedInvocationPhrase", @"donationMetadata", @"parameterImages"];
}

- (instancetype)init
{
	if (!(self = [super init]))
		return nil;
	_identifier = [[NSUUID UUID] UUIDString];
	_images = [NSMutableDictionary new];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	return decodeKeys([self init], coder);
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	encodeKeys(self, coder);
}

- (id)copyWithZone:(NSZone *)zone
{
	return copyKeys(self, zone);
}

- (NSDictionary *)parameterImages
{
	return [_images copy];
}

- (void)setParameterImages:(NSDictionary *)images
{
	_images = [images mutableCopy];
}

- (void)setImage:(INImage *)image forParameterNamed:(NSString *)parameterName
{
	if (image)
		_images[parameterName] = image;
	else
		[_images removeObjectForKey: parameterName];
}

- (INImage *)imageForParameterNamed:(NSString *)parameterName
{
	return _images[parameterName];
}

- (INImage *)keyImage
{
	return nil;
}

@end

@implementation INSendMessageAttachment
IN_CODED(@"audioMessageFile")
IN_BLANK_INIT

+ (instancetype)attachmentWithAudioMessageFile:(INFile *)audioMessageFile
{
	INSendMessageAttachment *attachment = [[self alloc] initForCopy];
	attachment->_audioMessageFile = audioMessageFile;
	return attachment;
}

@end

@implementation INSendMessageIntent

+ (NSArray<NSString *> *)darlingCodedKeys
{
	return [[super darlingCodedKeys] arrayByAddingObjectsFromArray: @[@"recipients", @"outgoingMessageType", @"content",
		@"speakableGroupName", @"conversationIdentifier", @"serviceName", @"sender", @"attachments"]];
}

- (instancetype)initWithRecipients:(NSArray<INPerson *> *)recipients outgoingMessageType:(INOutgoingMessageType)outgoingMessageType content:(NSString *)content speakableGroupName:(INSpeakableString *)speakableGroupName conversationIdentifier:(NSString *)conversationIdentifier serviceName:(NSString *)serviceName sender:(INPerson *)sender attachments:(NSArray<INSendMessageAttachment *> *)attachments
{
	if (!(self = [super init]))
		return nil;
	_recipients = [recipients copy];
	_outgoingMessageType = outgoingMessageType;
	_content = [content copy];
	_speakableGroupName = [speakableGroupName copy];
	_conversationIdentifier = [conversationIdentifier copy];
	_serviceName = [serviceName copy];
	_sender = [sender copy];
	_attachments = [attachments copy];
	return self;
}

// The key image of a message intent is the image of the group (set as the parameter speakableGroupName), else the
// sender's image.
- (INImage *)keyImage
{
	return [self imageForParameterNamed: @"speakableGroupName"] ?: _sender.image;
}

@end

@implementation INCallRecordFilter
IN_CODED()
@end

@implementation INCallRecord
IN_CODED(@"identifier", @"dateCreated", @"callRecordType", @"callCapability", @"callDuration", @"unseen")
IN_BLANK_INIT

- (instancetype)initWithIdentifier:(NSString *)identifier dateCreated:(NSDate *)dateCreated callRecordType:(INCallRecordType)callRecordType callCapability:(INCallCapability)callCapability callDuration:(NSNumber *)callDuration unseen:(NSNumber *)unseen
{
	if (!(self = [super init]))
		return nil;
	_identifier = [identifier copy];
	_dateCreated = [dateCreated copy];
	_callRecordType = callRecordType;
	_callCapability = callCapability;
	_callDuration = [callDuration copy];
	_unseen = [unseen copy];
	return self;
}

@end

@implementation INStartCallIntent

+ (NSArray<NSString *> *)darlingCodedKeys
{
	return [[super darlingCodedKeys] arrayByAddingObjectsFromArray: @[@"callRecordFilter", @"callRecordToCallBack",
		@"audioRoute", @"destinationType", @"contacts", @"callCapability"]];
}

- (instancetype)initWithCallRecordFilter:(INCallRecordFilter *)callRecordFilter callRecordToCallBack:(INCallRecord *)callRecordToCallBack audioRoute:(INCallAudioRoute)audioRoute destinationType:(INCallDestinationType)destinationType contacts:(NSArray<INPerson *> *)contacts callCapability:(INCallCapability)callCapability
{
	if (!(self = [super init]))
		return nil;
	_callRecordFilter = [callRecordFilter copy];
	_callRecordToCallBack = [callRecordToCallBack copy];
	_audioRoute = audioRoute;
	_destinationType = destinationType;
	_contacts = [contacts copy];
	_callCapability = callCapability;
	return self;
}

- (INImage *)keyImage
{
	return _contacts.count == 1 ? _contacts[0].image : nil;
}

@end

@implementation INIntentResponse
IN_CODED(@"userActivity")
@end

@implementation INInteraction
IN_CODED(@"intent", @"intentResponse", @"intentHandlingStatus", @"direction", @"dateInterval", @"identifier",
	@"groupIdentifier")

- (instancetype)initForCopy
{
	if (!(self = [super init]))
		return nil;
	_identifier = [[NSUUID UUID] UUIDString];
	return self;
}

- (instancetype)initWithIntent:(INIntent *)intent response:(INIntentResponse *)response
{
	if (!(self = [self initForCopy]))
		return nil;
	_intent = [intent copy];
	_intentResponse = [response copy];
	_intentHandlingStatus = response ? INIntentHandlingStatusSuccess : INIntentHandlingStatusUnspecified;
	return self;
}

static void completeOnMain(void (^completion)(NSError *))
{
	if (completion)
		dispatch_async(dispatch_get_main_queue(), ^{
			completion(nil);
		});
}

- (void)donateInteractionWithCompletion:(void (^)(NSError *))completion
{
	completeOnMain(completion);
}

+ (void)deleteAllInteractionsWithCompletion:(void (^)(NSError *))completion
{
	completeOnMain(completion);
}

+ (void)deleteInteractionsWithIdentifiers:(NSArray<NSString *> *)identifiers completion:(void (^)(NSError *))completion
{
	completeOnMain(completion);
}

+ (void)deleteInteractionsWithGroupIdentifier:(NSString *)groupIdentifier completion:(void (^)(NSError *))completion
{
	completeOnMain(completion);
}

@end

@implementation INShortcut
IN_CODED(@"intent", @"userActivity")
IN_BLANK_INIT

- (instancetype)initWithIntent:(INIntent *)intent
{
	if (intent == nil)
		return nil;
	if (!(self = [super init]))
		return nil;
	_intent = [intent copy];
	return self;
}

- (instancetype)initWithUserActivity:(NSUserActivity *)userActivity
{
	if (!(self = [super init]))
		return nil;
	_userActivity = userActivity;
	return self;
}

@end

@implementation INRelevanceProvider
IN_CODED()
IN_BLANK_INIT
@end

@implementation INDateRelevanceProvider

+ (NSArray<NSString *> *)darlingCodedKeys
{
	return @[@"startDate", @"endDate"];
}

- (instancetype)initWithStartDate:(NSDate *)startDate endDate:(NSDate *)endDate
{
	if (!(self = [super initForCopy]))
		return nil;
	_startDate = [startDate copy];
	_endDate = [endDate copy];
	return self;
}

@end

@implementation INRelevantShortcut
IN_CODED(@"relevanceProviders", @"watchTemplate", @"shortcutRole", @"shortcut", @"widgetKind")
IN_BLANK_INIT

- (instancetype)initWithShortcut:(INShortcut *)shortcut
{
	if (!(self = [super init]))
		return nil;
	_shortcut = [shortcut copy];
	_relevanceProviders = @[];
	return self;
}

@end

@implementation INRelevantShortcutStore

+ (INRelevantShortcutStore *)defaultStore
{
	static INRelevantShortcutStore *shared;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		shared = [INRelevantShortcutStore new];
	});
	return shared;
}

- (void)setRelevantShortcuts:(NSArray<INRelevantShortcut *> *)shortcuts completionHandler:(void (^)(NSError *))completionHandler
{
	completeOnMain(completionHandler);
}

@end

@implementation INVocabulary

+ (instancetype)sharedVocabulary
{
	static INVocabulary *shared;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		shared = [INVocabulary new];
	});
	return shared;
}

- (void)setVocabularyStrings:(NSOrderedSet<NSString *> *)vocabulary ofType:(INVocabularyStringType)type
{
}

- (void)setVocabulary:(NSOrderedSet<id> *)vocabulary ofType:(INVocabularyStringType)type
{
}

- (void)removeAllVocabularyStrings
{
}

@end

@implementation INExtension

- (id)handlerForIntent:(INIntent *)intent
{
	return self;
}

@end

@implementation INMessage
IN_CODED(@"identifier", @"conversationIdentifier", @"content", @"dateSent", @"sender", @"recipients", @"messageType")
IN_BLANK_INIT

- (instancetype)initWithIdentifier:(NSString *)identifier conversationIdentifier:(NSString *)conversationIdentifier content:(NSString *)content dateSent:(NSDate *)dateSent sender:(INPerson *)sender recipients:(NSArray<INPerson *> *)recipients messageType:(INMessageType)messageType
{
	if (!(self = [super init]))
		return nil;
	_identifier = [identifier copy];
	_conversationIdentifier = [conversationIdentifier copy];
	_content = [content copy];
	_dateSent = [dateSent copy];
	_sender = [sender copy];
	_recipients = [recipients copy];
	_messageType = messageType;
	return self;
}
@end

@implementation INStartAudioCallIntent
IN_MORE_KEYS(@"destinationType", @"contacts")

- (instancetype)initWithDestinationType:(INCallDestinationType)destinationType contacts:(NSArray<INPerson *> *)contacts
{
	if (!(self = [super init]))
		return nil;
	_destinationType = destinationType;
	_contacts = [contacts copy];
	return self;
}
@end

@implementation INStartVideoCallIntent
IN_MORE_KEYS(@"contacts")

- (instancetype)initWithContacts:(NSArray<INPerson *> *)contacts
{
	if (!(self = [super init]))
		return nil;
	_contacts = [contacts copy];
	return self;
}
@end

@implementation INSearchForMessagesIntent
IN_MORE_KEYS(@"recipients", @"senders", @"searchTerms", @"attributes", @"dateTimeRange", @"identifiers", @"notificationIdentifiers", @"speakableGroupNames", @"conversationIdentifiers")

- (instancetype)initWithRecipients:(NSArray<INPerson *> *)recipients senders:(NSArray<INPerson *> *)senders searchTerms:(NSArray<NSString *> *)searchTerms attributes:(INMessageAttributeOptions)attributes dateTimeRange:(INDateComponentsRange *)dateTimeRange identifiers:(NSArray<NSString *> *)identifiers notificationIdentifiers:(NSArray<NSString *> *)notificationIdentifiers speakableGroupNames:(NSArray<INSpeakableString *> *)speakableGroupNames conversationIdentifiers:(NSArray<NSString *> *)conversationIdentifiers
{
	if (!(self = [super init]))
		return nil;
	_recipients = [recipients copy];
	_senders = [senders copy];
	_searchTerms = [searchTerms copy];
	_attributes = attributes;
	_dateTimeRange = dateTimeRange;
	_identifiers = [identifiers copy];
	_notificationIdentifiers = [notificationIdentifiers copy];
	_speakableGroupNames = [speakableGroupNames copy];
	_conversationIdentifiers = [conversationIdentifiers copy];
	return self;
}
@end

@implementation INSetMessageAttributeIntent
IN_MORE_KEYS(@"identifiers", @"attribute")

- (instancetype)initWithIdentifiers:(NSArray<NSString *> *)identifiers attribute:(INMessageAttribute)attribute
{
	if (!(self = [super init]))
		return nil;
	_identifiers = [identifiers copy];
	_attribute = attribute;
	return self;
}
@end

@implementation INStartAudioCallIntentResponse
IN_MORE_KEYS(@"code")

- (instancetype)initWithCode:(INStartAudioCallIntentResponseCode)code userActivity:(NSUserActivity *)userActivity
{
	if (!(self = [super init]))
		return nil;
	_code = code;
	self.userActivity = userActivity;
	return self;
}
@end

@implementation INStartVideoCallIntentResponse
IN_MORE_KEYS(@"code")

- (instancetype)initWithCode:(INStartVideoCallIntentResponseCode)code userActivity:(NSUserActivity *)userActivity
{
	if (!(self = [super init]))
		return nil;
	_code = code;
	self.userActivity = userActivity;
	return self;
}
@end

@implementation INStartCallIntentResponse
IN_MORE_KEYS(@"code")

- (instancetype)initWithCode:(INStartCallIntentResponseCode)code userActivity:(NSUserActivity *)userActivity
{
	if (!(self = [super init]))
		return nil;
	_code = code;
	self.userActivity = userActivity;
	return self;
}
@end

@implementation INSearchForMessagesIntentResponse
IN_MORE_KEYS(@"code", @"messages")

- (instancetype)initWithCode:(INSearchForMessagesIntentResponseCode)code userActivity:(NSUserActivity *)userActivity
{
	if (!(self = [super init]))
		return nil;
	_code = code;
	self.userActivity = userActivity;
	return self;
}
@end

@implementation INSendMessageIntentResponse
IN_MORE_KEYS(@"code", @"sentMessages")

- (instancetype)initWithCode:(INSendMessageIntentResponseCode)code userActivity:(NSUserActivity *)userActivity
{
	if (!(self = [super init]))
		return nil;
	_code = code;
	self.userActivity = userActivity;
	return self;
}
@end

@implementation INSetMessageAttributeIntentResponse
IN_MORE_KEYS(@"code")

- (instancetype)initWithCode:(INSetMessageAttributeIntentResponseCode)code userActivity:(NSUserActivity *)userActivity
{
	if (!(self = [super init]))
		return nil;
	_code = code;
	self.userActivity = userActivity;
	return self;
}
@end

// A result is a value that the extension hands back to the system; Darling has no Siri that would read it.
@implementation INIntentResolutionResult

+ (instancetype)needsValue
{
	return [self new];
}

+ (instancetype)notRequired
{
	return [self new];
}

+ (instancetype)unsupported
{
	return [self new];
}

@end

@implementation INPersonResolutionResult

+ (instancetype)successWithResolvedPerson:(INPerson *)resolvedPerson
{
	return [self new];
}

+ (instancetype)disambiguationWithPeopleToDisambiguate:(NSArray<INPerson *> *)people
{
	return [self new];
}

+ (instancetype)confirmationRequiredWithPersonToConfirm:(INPerson *)person
{
	return [self new];
}

@end

@implementation INStringResolutionResult

+ (instancetype)successWithResolvedString:(NSString *)resolvedString
{
	return [self new];
}

+ (instancetype)disambiguationWithStringsToDisambiguate:(NSArray<NSString *> *)strings
{
	return [self new];
}

+ (instancetype)confirmationRequiredWithStringToConfirm:(NSString *)string
{
	return [self new];
}

@end

@implementation INObjectResolutionResult

+ (instancetype)successWithResolvedObject:(INObject *)resolvedObject
{
	return resolvedObject != nil ? [self new] : nil;
}

+ (instancetype)disambiguationWithObjectsToDisambiguate:(NSArray<INObject *> *)objects
{
	return objects.count != 0 ? [self new] : nil;
}

+ (instancetype)confirmationRequiredWithObjectToConfirm:(INObject *)object
{
	return [self new];
}

@end

@implementation INDateComponentsRangeResolutionResult

+ (instancetype)successWithResolvedDateComponentsRange:(INDateComponentsRange *)range
{
	return [self new];
}

+ (instancetype)disambiguationWithDateComponentsRangesToDisambiguate:(NSArray<INDateComponentsRange *> *)ranges
{
	return [self new];
}

+ (instancetype)confirmationRequiredWithDateComponentsRangeToConfirm:(INDateComponentsRange *)range
{
	return [self new];
}

@end

@implementation INCallCapabilityResolutionResult

+ (instancetype)successWithResolvedCallCapability:(INCallCapability)callCapability
{
	return [self new];
}

+ (instancetype)confirmationRequiredWithCallCapabilityToConfirm:(INCallCapability)callCapability
{
	return [self new];
}

@end

@implementation INEnumResolutionResult

+ (instancetype)successWithResolvedValue:(NSInteger)resolvedValue
{
	return [self new];
}

+ (instancetype)confirmationRequiredWithValueToConfirm:(NSInteger)valueToConfirm
{
	return [self new];
}

@end

@implementation INSendMessageRecipientResolutionResult

+ (instancetype)unsupportedForReason:(INSendMessageRecipientUnsupportedReason)reason
{
	return [self unsupported];
}

- (instancetype)initWithPersonResolutionResult:(INPersonResolutionResult *)personResolutionResult
{
	return [[self class] needsValue];
}

@end

@implementation INStartCallContactResolutionResult

+ (instancetype)unsupportedForReason:(INStartCallContactUnsupportedReason)reason
{
	return [self unsupported];
}

- (instancetype)initWithPersonResolutionResult:(INPersonResolutionResult *)personResolutionResult
{
	return [[self class] needsValue];
}

@end

@implementation INStartCallCallCapabilityResolutionResult

+ (instancetype)unsupportedForReason:(INStartCallCallCapabilityUnsupportedReason)reason
{
	return [self unsupported];
}

- (instancetype)initWithCallCapabilityResolutionResult:(INCallCapabilityResolutionResult *)callCapabilityResolutionResult
{
	return [[self class] needsValue];
}

@end

// Subclass hierarchies observed on macOS 26 (in6-probe9-20261226, p-intents-ui):
// INConfigureHomeIntent, INShowHomeIntent, INCreateTimerIntent, and
// INShowPersonInteractionsIntent all subclass INIntent and conform to
// NSSecureCoding (+supportsSecureCoding == YES) and NSCopying.
#define IN_FORWARDING_INTENT_STUB(cls) \
@implementation cls \
- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
{ \
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
} \
- (void)forwardInvocation:(NSInvocation *)anInvocation \
{ \
	DarlingStubForwardInvocation(self, anInvocation); \
} \
+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
{ \
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
} \
+ (void)forwardInvocation:(NSInvocation *)anInvocation \
{ \
	DarlingStubForwardInvocation(self, anInvocation); \
} \
@end

IN_FORWARDING_INTENT_STUB(INConfigureHomeIntent)
IN_FORWARDING_INTENT_STUB(INShowHomeIntent)
IN_FORWARDING_INTENT_STUB(INCreateTimerIntent)
IN_FORWARDING_INTENT_STUB(INShowPersonInteractionsIntent)
// The same was observed on macOS 26.7.3.
IN_FORWARDING_INTENT_STUB(INReportIncidentIntent)

// Media playback and prices. What the documentation leaves open (price order, equality, copies, defaults) was
// measured with the public API on macOS 26.7.3. Test: tests/src/intents_media.m

@implementation INCurrencyAmount
IN_CODED_IMMUTABLE(@"amount", @"currencyCode")
IN_BLANK_INIT

- (instancetype)initWithAmount:(NSDecimalNumber *)amount currencyCode:(NSString *)currencyCode
{
	if (!(self = [super init]))
		return nil;
	_amount = [amount copy];
	_currencyCode = [currencyCode copy];
	return self;
}

- (BOOL)isEqual:(id)object
{
	if (![object isKindOfClass: [INCurrencyAmount class]])
		return NO;
	INCurrencyAmount *other = object;
	return sameOrEqual(self.amount, other.amount) && sameOrEqual(self.currencyCode, other.currencyCode);
}

- (NSUInteger)hash
{
	return self.amount.hash * 31 + self.currencyCode.hash;
}

@end

@implementation INPriceRange
IN_CODED_IMMUTABLE(@"minimumPrice", @"maximumPrice", @"currencyCode")
IN_BLANK_INIT

- (instancetype)initWithMinimum:(NSDecimalNumber *)minimum maximum:(NSDecimalNumber *)maximum currencyCode:(NSString *)currencyCode
{
	if (!(self = [super init]))
		return nil;
	_minimumPrice = minimum;
	_maximumPrice = maximum;
	_currencyCode = [currencyCode copy];
	return self;
}

- (instancetype)initWithRangeBetweenPrice:(NSDecimalNumber *)firstPrice andPrice:(NSDecimalNumber *)secondPrice currencyCode:(NSString *)currencyCode
{
	BOOL ordered = [firstPrice compare: secondPrice] != NSOrderedDescending;
	return [self initWithMinimum: ordered ? firstPrice : secondPrice maximum: ordered ? secondPrice : firstPrice currencyCode: currencyCode];
}

- (instancetype)initWithMaximumPrice:(NSDecimalNumber *)maximumPrice currencyCode:(NSString *)currencyCode
{
	return [self initWithMinimum: nil maximum: maximumPrice currencyCode: currencyCode];
}

- (instancetype)initWithMinimumPrice:(NSDecimalNumber *)minimumPrice currencyCode:(NSString *)currencyCode
{
	return [self initWithMinimum: minimumPrice maximum: nil currencyCode: currencyCode];
}

- (instancetype)initWithPrice:(NSDecimalNumber *)price currencyCode:(NSString *)currencyCode
{
	return [self initWithMinimum: price maximum: price currencyCode: currencyCode];
}

- (BOOL)isEqual:(id)object
{
	if (![object isKindOfClass: [INPriceRange class]])
		return NO;
	INPriceRange *other = object;
	return sameOrEqual(self.minimumPrice, other.minimumPrice) && sameOrEqual(self.maximumPrice, other.maximumPrice)
		&& sameOrEqual(self.currencyCode, other.currencyCode);
}

- (NSUInteger)hash
{
	return (self.minimumPrice.hash * 31 + self.maximumPrice.hash) * 31 + self.currencyCode.hash;
}

@end

@implementation INMediaItem
IN_CODED_IMMUTABLE(@"identifier", @"title", @"type", @"artwork", @"artist")
IN_BLANK_INIT

- (instancetype)initWithIdentifier:(NSString *)identifier title:(NSString *)title type:(INMediaItemType)type artwork:(INImage *)artwork artist:(NSString *)artist
{
	if (!(self = [super init]))
		return nil;
	_identifier = [identifier copy];
	_title = [title copy];
	_type = type;
	_artwork = [artwork copy];
	_artist = [artist copy];
	return self;
}

- (instancetype)initWithIdentifier:(NSString *)identifier title:(NSString *)title type:(INMediaItemType)type artwork:(INImage *)artwork
{
	return [self initWithIdentifier: identifier title: title type: type artwork: artwork artist: nil];
}

// The artwork doesn't count.
- (BOOL)isEqual:(id)object
{
	if (![object isKindOfClass: [INMediaItem class]])
		return NO;
	INMediaItem *other = object;
	return self.type == other.type && sameOrEqual(self.identifier, other.identifier) && sameOrEqual(self.title, other.title)
		&& sameOrEqual(self.artist, other.artist);
}

- (NSUInteger)hash
{
	return ((self.identifier.hash * 31 + self.title.hash) * 31 + self.artist.hash) * 31 + self.type;
}

@end

@implementation INPlayMediaIntent
IN_MORE_KEYS(@"mediaItems", @"mediaContainer", @"playShuffled", @"playbackRepeatMode", @"resumePlayback",
	@"playbackQueueLocation", @"playbackSpeed", @"mediaSearch")

- (instancetype)initWithMediaItems:(NSArray<INMediaItem *> *)mediaItems mediaContainer:(INMediaItem *)mediaContainer playShuffled:(NSNumber *)playShuffled playbackRepeatMode:(INPlaybackRepeatMode)playbackRepeatMode resumePlayback:(NSNumber *)resumePlayback playbackQueueLocation:(INPlaybackQueueLocation)playbackQueueLocation playbackSpeed:(NSNumber *)playbackSpeed mediaSearch:(INMediaSearch *)mediaSearch
{
	if (!(self = [super init]))
		return nil;
	_mediaItems = [mediaItems copy];
	_mediaContainer = [mediaContainer copy];
	_playShuffled = [playShuffled copy];
	_playbackRepeatMode = playbackRepeatMode;
	_resumePlayback = [resumePlayback copy];
	_playbackQueueLocation = playbackQueueLocation;
	_playbackSpeed = [playbackSpeed copy];
	// INMediaSearch is only declared here.
	_mediaSearch = [(id)mediaSearch copy];
	return self;
}

- (instancetype)initWithMediaItems:(NSArray<INMediaItem *> *)mediaItems mediaContainer:(INMediaItem *)mediaContainer playShuffled:(NSNumber *)playShuffled playbackRepeatMode:(INPlaybackRepeatMode)playbackRepeatMode resumePlayback:(NSNumber *)resumePlayback
{
	return [self initWithMediaItems: mediaItems mediaContainer: mediaContainer playShuffled: playShuffled
		playbackRepeatMode: playbackRepeatMode resumePlayback: resumePlayback
		playbackQueueLocation: INPlaybackQueueLocationUnknown playbackSpeed: nil mediaSearch: nil];
}

- (INImage *)keyImage
{
	for (INMediaItem *item in _mediaItems) {
		if (item.artwork != nil)
			return item.artwork;
	}
	return _mediaContainer.artwork;
}

@end

@implementation INPlayMediaIntentResponse
IN_MORE_KEYS(@"code", @"nowPlayingInfo")

- (instancetype)initWithCode:(INPlayMediaIntentResponseCode)code userActivity:(NSUserActivity *)userActivity
{
	if (!(self = [super init]))
		return nil;
	_code = code;
	self.userActivity = userActivity;
	return self;
}

@end

@implementation INPreferences

// There is no Siri, and a user cannot change that. macOS answers NotDetermined before the first request, which would
// tell an app to ask.
+ (INSiriAuthorizationStatus)siriAuthorizationStatus
{
	return INSiriAuthorizationStatusRestricted;
}

+ (void)requestSiriAuthorization:(void (^)(INSiriAuthorizationStatus status))handler
{
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
		handler([self siriAuthorizationStatus]);
	});
}

// macOS 26.7.3 answered nil to a process without authorization, although the API is declared nonnull.
+ (NSString *)siriLanguageCode
{
	NSString *none = nil;
	return none;
}

@end

@implementation INUpcomingMediaManager

+ (INUpcomingMediaManager *)sharedManager
{
	static INUpcomingMediaManager *manager;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		manager = [self new];
	});
	return manager;
}

- (void)setSuggestedMediaIntents:(NSOrderedSet<INPlayMediaIntent *> *)intents
{
}

- (void)setPredictionMode:(INUpcomingMediaPredictionMode)mode forType:(INMediaItemType)type
{
}

@end

// Restaurants, reservations and cards. Defaults, equality, copies and archives are as measured with the public API on
// macOS 26.7.3, except where that loses state or breaks a contract. There
// - a copied INGetAvailableRestaurantReservationBookingDefaultsIntent has no restaurant;
// - a copied INRestaurantGuest is the same object, so it changes along with the original;
// - INBookRestaurantReservationIntent ignores the party size when compared;
// - an empty offer or booking intent does not equal its copy and cannot be archived;
// - equal objects can have different hashes.
// Test: tests/src/intents_restaurants.m

// What an object is compared by: its coded keys, for an intent only those it adds to INIntent (or the identifier).
static NSArray<NSString *> *valueKeys(id object)
{
	NSArray<NSString *> *keys = [(Class<INDarlingCodedKeys>) [object class] darlingCodedKeys];
	if (![object isKindOfClass: [INIntent class]])
		return keys;
	NSUInteger inherited = [INIntent darlingCodedKeys].count;
	return keys.count > inherited ? [keys subarrayWithRange: NSMakeRange(inherited, keys.count - inherited)] : @[@"identifier"];
}

static BOOL equalValues(id a, id b)
{
	if ([a class] != [b class])
		return NO;
	for (NSString *key in valueKeys(a)) {
		if (!sameOrEqual([a valueForKey: key], [b valueForKey: key]))
			return NO;
	}
	return YES;
}

static NSUInteger hashValues(id object)
{
	NSUInteger hash = 0;
	for (NSString *key in valueKeys(object))
		hash = hash * 31 + [[object valueForKey: key] hash];
	return hash;
}

#define IN_VALUE_EQUALITY \
	- (BOOL)isEqual:(id)object { return equalValues(self, object); } \
	- (NSUInteger)hash { return hashValues(self); }

@implementation INRestaurant
IN_CODED(@"location", @"name", @"vendorIdentifier", @"restaurantIdentifier")

- (instancetype)initWithLocation:(CLLocation *)location name:(NSString *)name vendorIdentifier:(NSString *)vendorIdentifier restaurantIdentifier:(NSString *)restaurantIdentifier
{
	if (!(self = [super init]))
		return nil;
	_location = [location copy];
	_name = [name copy];
	_vendorIdentifier = [vendorIdentifier copy];
	_restaurantIdentifier = [restaurantIdentifier copy];
	return self;
}

// CLLocation has no equality of its own.
- (BOOL)isEqual:(id)object
{
	if (![object isKindOfClass: [INRestaurant class]])
		return NO;
	INRestaurant *other = object;
	CLLocationCoordinate2D a = self.location.coordinate, b = other.location.coordinate;
	return (self.location == nil) == (other.location == nil) && a.latitude == b.latitude && a.longitude == b.longitude
		&& sameOrEqual(self.name, other.name) && sameOrEqual(self.vendorIdentifier, other.vendorIdentifier)
		&& sameOrEqual(self.restaurantIdentifier, other.restaurantIdentifier);
}

- (NSUInteger)hash
{
	return (self.name.hash * 31 + self.vendorIdentifier.hash) * 31 + self.restaurantIdentifier.hash;
}

@end

@implementation INRestaurantGuest
IN_MORE_KEYS(@"phoneNumber", @"emailAddress")
IN_VALUE_EQUALITY

// macOS leaves the handle empty.
- (instancetype)initWithNameComponents:(NSPersonNameComponents *)nameComponents phoneNumber:(NSString *)phoneNumber emailAddress:(NSString *)emailAddress
{
	if (!(self = [super initWithPersonHandle: [[INPersonHandle alloc] initWithValue: @"" type: INPersonHandleTypeUnknown]
		nameComponents: nameComponents displayName: nil image: nil contactIdentifier: nil customIdentifier: nil]))
		return nil;
	_phoneNumber = [phoneNumber copy];
	_emailAddress = [emailAddress copy];
	return self;
}

@end

@implementation INRestaurantGuestDisplayPreferences
IN_CODED(@"nameFieldFirstNameOptional", @"nameFieldLastNameOptional", @"nameFieldShouldBeDisplayed",
	@"emailAddressFieldShouldBeDisplayed", @"phoneNumberFieldShouldBeDisplayed", @"nameEditable",
	@"emailAddressEditable", @"phoneNumberEditable")
IN_VALUE_EQUALITY

- (instancetype)init
{
	if (!(self = [super init]))
		return nil;
	_nameFieldShouldBeDisplayed = _emailAddressFieldShouldBeDisplayed = _phoneNumberFieldShouldBeDisplayed = YES;
	_nameEditable = _emailAddressEditable = _phoneNumberEditable = YES;
	return self;
}

@end

@implementation INRestaurantOffer
IN_CODED(@"offerTitleText", @"offerDetailText", @"offerIdentifier")
IN_VALUE_EQUALITY
@end

@implementation INRestaurantReservationBooking
IN_CODED(@"restaurant", @"bookingDescription", @"bookingDate", @"partySize", @"bookingIdentifier",
	@"bookingAvailable", @"offers", @"requiresManualRequest", @"requiresEmailAddress", @"requiresName",
	@"requiresPhoneNumber")
IN_VALUE_EQUALITY

- (instancetype)initWithRestaurant:(INRestaurant *)restaurant bookingDate:(NSDate *)bookingDate partySize:(NSUInteger)partySize bookingIdentifier:(NSString *)bookingIdentifier
{
	if (!(self = [super init]))
		return nil;
	_restaurant = [restaurant copy];
	_bookingDate = [bookingDate copy];
	_partySize = partySize;
	_bookingIdentifier = [bookingIdentifier copy];
	_bookingAvailable = YES;
	return self;
}

@end

@implementation INRestaurantReservationUserBooking
IN_MORE_KEYS(@"guest", @"advisementText", @"selectedOffer", @"guestProvidedSpecialRequestText", @"status",
	@"dateStatusModified")
IN_VALUE_EQUALITY

- (instancetype)initWithRestaurant:(INRestaurant *)restaurant bookingDate:(NSDate *)bookingDate partySize:(NSUInteger)partySize bookingIdentifier:(NSString *)bookingIdentifier guest:(INRestaurantGuest *)guest status:(INRestaurantReservationUserBookingStatus)status dateStatusModified:(NSDate *)dateStatusModified
{
	if (!(self = [super initWithRestaurant: restaurant bookingDate: bookingDate partySize: partySize bookingIdentifier: bookingIdentifier]))
		return nil;
	_guest = [guest copy];
	_status = status;
	_dateStatusModified = [dateStatusModified copy];
	return self;
}

@end

@implementation INBookRestaurantReservationIntent
IN_MORE_KEYS(@"restaurant", @"bookingDateComponents", @"partySize", @"bookingIdentifier", @"guest",
	@"selectedOffer", @"guestProvidedSpecialRequestText")
IN_VALUE_EQUALITY

- (instancetype)initWithRestaurant:(INRestaurant *)restaurant bookingDateComponents:(NSDateComponents *)bookingDateComponents partySize:(NSUInteger)partySize bookingIdentifier:(NSString *)bookingIdentifier guest:(INRestaurantGuest *)guest selectedOffer:(INRestaurantOffer *)selectedOffer guestProvidedSpecialRequestText:(NSString *)guestProvidedSpecialRequestText
{
	if (!(self = [super init]))
		return nil;
	_restaurant = [restaurant copy];
	_bookingDateComponents = [bookingDateComponents copy];
	_partySize = partySize;
	_bookingIdentifier = [bookingIdentifier copy];
	_guest = [guest copy];
	_selectedOffer = [selectedOffer copy];
	_guestProvidedSpecialRequestText = [guestProvidedSpecialRequestText copy];
	return self;
}

@end

@implementation INGetAvailableRestaurantReservationBookingsIntent
IN_MORE_KEYS(@"restaurant", @"partySize", @"preferredBookingDateComponents", @"maximumNumberOfResults",
	@"earliestBookingDateForResults", @"latestBookingDateForResults")
IN_VALUE_EQUALITY

- (instancetype)initWithRestaurant:(INRestaurant *)restaurant partySize:(NSUInteger)partySize preferredBookingDateComponents:(NSDateComponents *)preferredBookingDateComponents maximumNumberOfResults:(NSNumber *)maximumNumberOfResults earliestBookingDateForResults:(NSDate *)earliestBookingDateForResults latestBookingDateForResults:(NSDate *)latestBookingDateForResults
{
	if (!(self = [super init]))
		return nil;
	_restaurant = [restaurant copy];
	_partySize = partySize;
	_preferredBookingDateComponents = [preferredBookingDateComponents copy];
	_maximumNumberOfResults = [maximumNumberOfResults copy];
	_earliestBookingDateForResults = [earliestBookingDateForResults copy];
	_latestBookingDateForResults = [latestBookingDateForResults copy];
	return self;
}

@end

@implementation INGetAvailableRestaurantReservationBookingDefaultsIntent
IN_MORE_KEYS(@"restaurant")
IN_VALUE_EQUALITY

- (instancetype)initWithRestaurant:(INRestaurant *)restaurant
{
	if (!(self = [super init]))
		return nil;
	_restaurant = [restaurant copy];
	return self;
}

@end

@implementation INGetUserCurrentRestaurantReservationBookingsIntent
IN_MORE_KEYS(@"restaurant", @"reservationIdentifier", @"maximumNumberOfResults",
	@"earliestBookingDateForResults")
IN_VALUE_EQUALITY

- (instancetype)initWithRestaurant:(INRestaurant *)restaurant reservationIdentifier:(NSString *)reservationIdentifier maximumNumberOfResults:(NSNumber *)maximumNumberOfResults earliestBookingDateForResults:(NSDate *)earliestBookingDateForResults
{
	if (!(self = [super init]))
		return nil;
	_restaurant = [restaurant copy];
	_reservationIdentifier = [reservationIdentifier copy];
	_maximumNumberOfResults = [maximumNumberOfResults copy];
	_earliestBookingDateForResults = [earliestBookingDateForResults copy];
	return self;
}

@end

@implementation INGetRestaurantGuestIntent
IN_VALUE_EQUALITY
@end

@implementation INBookRestaurantReservationIntentResponse
IN_MORE_KEYS(@"code", @"userBooking")
IN_VALUE_EQUALITY

- (instancetype)initWithCode:(INBookRestaurantReservationIntentCode)code userActivity:(NSUserActivity *)userActivity
{
	if (!(self = [super init]))
		return nil;
	_code = code;
	self.userActivity = userActivity;
	return self;
}

@end

@implementation INGetAvailableRestaurantReservationBookingsIntentResponse
IN_MORE_KEYS(@"code", @"availableBookings", @"localizedRestaurantDescriptionText",
	@"localizedBookingAdvisementText", @"termsAndConditions")
IN_VALUE_EQUALITY

- (instancetype)initWithAvailableBookings:(NSArray<INRestaurantReservationBooking *> *)availableBookings code:(INGetAvailableRestaurantReservationBookingsIntentCode)code userActivity:(NSUserActivity *)userActivity
{
	if (!(self = [super init]))
		return nil;
	_code = code;
	_availableBookings = [availableBookings copy];
	self.userActivity = userActivity;
	return self;
}

@end

@implementation INGetAvailableRestaurantReservationBookingDefaultsIntentResponse
IN_MORE_KEYS(@"code", @"defaultPartySize", @"defaultBookingDate", @"maximumPartySize", @"minimumPartySize",
	@"providerImage")
IN_VALUE_EQUALITY

- (instancetype)initWithDefaultPartySize:(NSUInteger)defaultPartySize defaultBookingDate:(NSDate *)defaultBookingDate code:(INGetAvailableRestaurantReservationBookingDefaultsIntentResponseCode)code userActivity:(NSUserActivity *)userActivity
{
	if (!(self = [super init]))
		return nil;
	_code = code;
	_defaultPartySize = defaultPartySize;
	_defaultBookingDate = [defaultBookingDate copy];
	self.userActivity = userActivity;
	return self;
}

@end

@implementation INGetUserCurrentRestaurantReservationBookingsIntentResponse
IN_MORE_KEYS(@"code", @"userCurrentBookings")
IN_VALUE_EQUALITY

- (instancetype)initWithUserCurrentBookings:(NSArray<INRestaurantReservationUserBooking *> *)userCurrentBookings code:(INGetUserCurrentRestaurantReservationBookingsIntentResponseCode)code userActivity:(NSUserActivity *)userActivity
{
	if (!(self = [super init]))
		return nil;
	_code = code;
	_userCurrentBookings = [userCurrentBookings copy];
	self.userActivity = userActivity;
	return self;
}

@end

@implementation INGetRestaurantGuestIntentResponse
IN_MORE_KEYS(@"code", @"guest", @"guestDisplayPreferences")
IN_VALUE_EQUALITY

- (instancetype)initWithCode:(INGetRestaurantGuestIntentResponseCode)code userActivity:(NSUserActivity *)userActivity
{
	if (!(self = [super init]))
		return nil;
	_code = code;
	self.userActivity = userActivity;
	return self;
}

@end

@implementation INDefaultCardTemplate
IN_CODED(@"title", @"subtitle", @"image")
IN_VALUE_EQUALITY

- (instancetype)initWithTitle:(NSString *)title
{
	if (!(self = [super init]))
		return nil;
	_title = [title copy];
	return self;
}

@end

// Rides, as measured with the public API on macOS 26.7.3, except that there a copied or decoded INCancelRideIntent or
// INSendRideFeedbackIntent gets a new identifier. Test: tests/src/intents_rides.m

// Two requests for the same ride are not equal: an intent equals only its own copies and archives.
#define IN_IDENTIFIER_EQUALITY \
	- (BOOL)isEqual:(id)object { return [object class] == [self class] && sameOrEqual(self.identifier, [object identifier]); } \
	- (NSUInteger)hash { return self.identifier.hash; }

// An intent keeps a plain placemark, also when it is given an MKPlacemark.
static CLPlacemark *plainPlacemark(CLPlacemark *placemark)
{
	return placemark != nil ? [[CLPlacemark alloc] initWithPlacemark: placemark] : nil;
}

@implementation INRequestRideIntent
IN_MORE_KEYS(@"pickupLocation", @"dropOffLocation", @"rideOptionName", @"partySize")
IN_IDENTIFIER_EQUALITY

- (instancetype)initWithPickupLocation:(CLPlacemark *)pickupLocation dropOffLocation:(CLPlacemark *)dropOffLocation rideOptionName:(INSpeakableString *)rideOptionName partySize:(NSNumber *)partySize paymentMethod:(INPaymentMethod *)paymentMethod scheduledPickupTime:(INDateComponentsRange *)scheduledPickupTime
{
	if (!(self = [super init]))
		return nil;
	_pickupLocation = plainPlacemark(pickupLocation);
	_dropOffLocation = plainPlacemark(dropOffLocation);
	_rideOptionName = [rideOptionName copy];
	_partySize = [partySize copy];
	_paymentMethod = paymentMethod;
	_scheduledPickupTime = scheduledPickupTime;
	return self;
}

@end

@implementation INListRideOptionsIntent
IN_MORE_KEYS(@"pickupLocation", @"dropOffLocation")
IN_IDENTIFIER_EQUALITY

- (instancetype)initWithPickupLocation:(CLPlacemark *)pickupLocation dropOffLocation:(CLPlacemark *)dropOffLocation
{
	if (!(self = [super init]))
		return nil;
	_pickupLocation = plainPlacemark(pickupLocation);
	_dropOffLocation = plainPlacemark(dropOffLocation);
	return self;
}

@end

@implementation INGetRideStatusIntent
IN_IDENTIFIER_EQUALITY
@end

@implementation INCancelRideIntent
IN_MORE_KEYS(@"rideIdentifier")

- (instancetype)initWithRideIdentifier:(NSString *)rideIdentifier
{
	if (!(self = [super init]))
		return nil;
	_rideIdentifier = [rideIdentifier copy];
	return self;
}

@end

@implementation INSendRideFeedbackIntent
IN_MORE_KEYS(@"rideIdentifier", @"rating", @"tip")

- (instancetype)initWithRideIdentifier:(NSString *)rideIdentifier
{
	if (!(self = [super init]))
		return nil;
	_rideIdentifier = [rideIdentifier copy];
	return self;
}

@end

@implementation INGetRideStatusIntentResponse
IN_MORE_KEYS(@"code")

- (instancetype)initWithCode:(INGetRideStatusIntentResponseCode)code userActivity:(NSUserActivity *)userActivity
{
	if (!(self = [super init]))
		return nil;
	_code = code;
	self.userActivity = userActivity;
	return self;
}

@end

@implementation CLPlacemark (INIntentsAdditions)

// The accuracies and the region of radius 0 are as measured on macOS 26.7.3. There the sublocality and the
// subadministrative area of the address are lost.
+ (instancetype)placemarkWithLocation:(CLLocation *)location name:(NSString *)name postalAddress:(CNPostalAddress *)postalAddress
{
	CLLocationCoordinate2D at = location.coordinate;
	NSMutableDictionary *address = [NSMutableDictionary dictionaryWithDictionary: [self _addressDictionaryWithPostalAddress: postalAddress] ?: @{}];
	address[@"Name"] = name;
	NSString *identifier = [NSString stringWithFormat: @"<%+.8f,%+.8f> radius 0.00", at.latitude, at.longitude];
	return [[self alloc] _initWithLocation: [[CLLocation alloc] initWithCoordinate: at altitude: 0 horizontalAccuracy: 100 verticalAccuracy: -1 timestamp: [NSDate date]]
		region: [[CLCircularRegion alloc] initWithCenter: at radius: 0 identifier: identifier]
		addressDictionary: address.count != 0 ? address : nil];
}

@end
