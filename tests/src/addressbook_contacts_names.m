// CFLAGS: -framework Foundation -framework AddressBook -fno-objc-arc
//
// Private AddressBook names that Contacts links. Also passes on macOS 26.7.3 with an English user.
// Prints PASS, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

// Superclass, and the protocols among copying (C), mutable copying (M) and secure coding (S)
static const char *const classes[][3] = {
	{ "ABACAccount", "NSObject", "S" },
	{ "ABACAccountStore", "NSObject", "" },
	{ "ABAccount", "NSObject", "" },
	{ "ABAccountComponents", "NSObject", "" },
	{ "ABAccountFactory", "NSObject", "" },
	{ "ABAccountRepository", "NSObject", "" },
	{ "ABAccountSearchPolicy", "NSObject", "" },
	{ "ABAccountStatus", "NSObject", "" },
	{ "ABAddressBookInitOptions", "NSObject", "" },
	{ "ABAddressBookURLFactory", "NSObject", "" },
	{ "ABAddressKitBridge", "NSObject", "" },
	{ "ABAllGroup", "ABSpecialGroup", "C" },
	{ "ABBookCommand", "NSObject", "" },
	{ "ABCN", "NSObject", "" },
	{ "ABCNAddressFormats", "NSObject", "" },
	{ "ABCNContact", "NSObject", "CMS" },
	{ "ABCNContactFetchRequest", "ABCNFetchRequest", "C" },
	{ "ABCNContactIdentifier", "NSObject", "CS" },
	{ "ABCNContactStore", "NSObject", "" },
	{ "ABCNLabeledValue", "NSObject", "S" },
	{ "ABDefaultAccountPreference", "NSObject", "" },
	{ "ABDSuggestionLogger", "NSObject", "" },
	{ "ABFetchesContactsForVCardExport", "NSObject", "" },
	{ "ABGlobalReference", "NSObject", "" },
	{ "ABGroup", "ABRecord", "C" },
	{ "ABGroupAcceptDropAction", "NSObject", "" },
	{ "ABManagedObjectContext", "NSManagedObjectContext", "*" },
	{ "ABMetadataOperationController", "NSObject", "" },
	{ "ABMetadataType", "NSObject", "" },
	{ "ABNameCollisionMap", "NSObject", "" },
	{ "ABNamesvCardFiles", "NSObject", "" },
	{ "ABPersistentStoreCoordinatorCache", "NSObject", "" },
	{ "ABPersonSorting", "NSObject", "" },
	{ "ABPersonVCardParsedResultBuilderFactory", "NSObject", "" },
	{ "ABPostalAddressFormatter", "NSObject", "" },
	{ "ABReadOnlyPersistenceBackendDecorator", "NSObject", "" },
	{ "ABShowAuthorizationPaneUIAction", "NSObject", "" },
	{ "ABSmartGroup", "ABGroup", "C" },
	{ "ABStaticAccountCollection", "NSObject", "" },
	{ "ABSummaryOperation", "NSOperation", "*" },
	{ "ABSyncManager", "NSObject", "" },
	{ "ABTracedLog", "NSObject", "" },
	{ "ABUndoManager", "NSUndoManager", "*" },
	{ "ABUserDefaults", "NSObject", "" },
	{ "ABVCardFileSerializer", "NSObject", "" },
	{ "PHXSource", "NSObject", "C" },
};

@interface UndoTarget : NSObject {
	NSString *_name;
}
@property (copy) NSString *name;
@end
@implementation UndoTarget
@synthesize name = _name;
@end

static void *address(const char *name)
{
	void *result = dlsym(RTLD_DEFAULT, name);
	if (!result) {
		printf("FAIL %s: missing\n", name);
		failures++;
	}
	return result;
}

static void checkClasses(void)
{
	for (size_t i = 0; i < sizeof(classes) / sizeof(*classes); i++) {
		Class class = objc_getClass(classes[i][0]);
		const char *super = class ? class_getName(class_getSuperclass(class)) : "none, class missing";
		char protocols[4] = "";
		if ([class conformsToProtocol: @protocol(NSCopying)])
			strcat(protocols, "C");
		if ([class conformsToProtocol: @protocol(NSMutableCopying)])
			strcat(protocols, "M");
		if ([class conformsToProtocol: @protocol(NSSecureCoding)])
			strcat(protocols, "S");
		// "*": inherited from a system class
		if (strcmp(super, classes[i][1]) != 0 || (strcmp(classes[i][2], "*") != 0 && strcmp(protocols, classes[i][2]) != 0)) {
			printf("FAIL %s: superclass %s, protocols %s\n", classes[i][0], super, protocols);
			failures++;
		}
	}
}

static void checkLabels(void)
{
	NSString *(*localized)(NSString *) = address("ABLocalizedPropertyOrLabel");
	NSString *(*english)(NSString *) = address("ABEnglishLocalizedPropertyOrLabel");
	if (!localized || !english)
		return;
	// How a label is worded is up to the system, so only that a known one gets a name to show.
	for (NSString *name in @[ @"_$!<Home>!$_", @"_$!<HomePage>!$_", @"_$!<HomeFAX>!$_", @"_$!<WorkFAX>!$_", @"_$!<iPhone>!$_", @"JobTitle", @"" ])
		CHECK([localized(name) length] > 0 && ![localized(name) isEqual: name] && [localized(name) rangeOfString: @"$"].length == 0);
	for (NSString *name in @[ @"_$!<FooBar>!$_", @"custom" ])
		CHECK([localized(name) isEqual: name]);
	CHECK(localized(nil) == nil && [english(@"_$!<Home>!$_") isEqual: @"_$!<Home>!$_"]);
}

static void checkFunctions(void)
{
	NSSize (*scale)(NSSize, NSSize) = address("ABScaleDownSizeToFitSize");
	CHECK(scale && NSEqualSizes(scale(NSMakeSize(200, 100), NSMakeSize(50, 50)), NSMakeSize(50, 25)));
	CHECK(scale && NSEqualSizes(scale(NSMakeSize(100, 200), NSMakeSize(50, 50)), NSMakeSize(25, 50)));
	CHECK(scale && NSEqualSizes(scale(NSMakeSize(10, 20), NSMakeSize(50, 50)), NSMakeSize(10, 20)));
	CHECK(scale && NSEqualSizes(scale(NSMakeSize(200, 100), NSMakeSize(50, 0)), NSZeroSize));

	NSDictionary *(*metrics)(NSString *, ...) = address("_ABDictionaryOfMetrics");
	CHECK(metrics && [metrics(@"a, b", 1.5, 2.0) isEqual: (@{ @"a": @1.5, @"b": @2 })]);

	void (*run)(id, void (^)(void)) = address("ABRunWithLock");
	NSLock *lock = [[NSLock new] autorelease];
	__block int inside = 0;
	if (run)
		run(lock, ^{ inside = [lock tryLock] ? 2 : 1; });
	CHECK(inside == 1 && [lock tryLock]);

	id (*make)(Class) = address("ABMake");
	CHECK(make && [make([NSObject class]) isMemberOfClass: [NSObject class]]);
	NSArray *(*keys)(void) = address("ABValueVisibilityDefaultKeys");
	CHECK(keys && [keys() count] == 22 && [[keys() lastObject] isEqual: @"ABAccountKeyVisible"]);
	NSDictionary *(*info)(id) = address("ABUserInfoWithMyProcessInfo");
	CHECK(info && [[info(nil) objectForKey: @"ABSenderProcessID"] intValue] == getpid() && [info(nil) count] == 3);
	NSDictionary *(*changes)(id) = address("ABUserInfoFromCoreDataUserInfo");
	CHECK(changes && [changes(@{}) isEqual: @{}]);
	NSString *(*activity)(void) = address("ABUserActivityTypeSpotlightSearchableItem"), *(*identifier)(void) = address("ABUserActivitySpotlightIdentifierKey");
	CHECK(activity && [activity() isEqual: @"com.apple.corespotlightitem"]);
	CHECK(identifier && [identifier() isEqual: @"kCSSearchableItemActivityIdentifier"]);
	NSString *(*string)(NSString *) = address("ABAddressBookCoreLocalizedString");
	CHECK(string && [string(@"NO_SUCH_KEY") isEqual: @"NO_SUCH_KEY"]);
	NSBundle *(*bundle)(void) = address("ABAddressBookFrameworkBundle");
	CHECK(bundle && [[bundle() bundlePath] hasSuffix: @"AddressBook.framework"]);
	address("ABAddressBookCoreFrameworkBundle");
	address("ABPostDatabaseResetNotificationWithExtraInfo");

	const NSInteger *threshold = address("ABPersonListDefaultSectioningThreshold");
	const uint32_t *keyword = address("ABImportFromAirDropKeyword");
	const int *flags = address("ABPerfLogFlags");
	CHECK(threshold && *threshold == 20 && keyword && *keyword == 0x41424144 && flags && *flags == 0);
}

static void checkUndo(void)
{
	NSUndoManager *undo = [[objc_getClass("ABUndoManager") new] autorelease];
	UndoTarget *target = [[UndoTarget new] autorelease];
	target.name = @"new";
	[[undo prepareWithInvocationTarget: target] setName: @"old"];
	CHECK([undo canUndo]);
	[undo undo];
	CHECK([target.name isEqual: @"old"]);
}

static void checkBlocks(void)
{
	BOOL (^*notNull)(id, id) = address("ABValueIsNotNull");
	CHECK(notNull && (*notNull)(@"key", @"") && (*notNull)(@"key", nil) && !(*notNull)(@"key", [NSNull null]));
	id (^*uniqueId)(id) = address("ABRecordToUniqueIdTransform"), (^*backing)(id) = address("ABPersonEntryBackingRecordIdentifiersTransform");
	CHECK(uniqueId && (*uniqueId)(@"no record") == nil && (*uniqueId)(nil) == nil);
	CHECK(backing && (*backing)(@"no entry") == nil);
	BOOL (^*isEntry)(id) = address("ABTableEntryIsPersonEntry"), (^*readOnly)(id) = address("sABRecordIsReadOnly");
	BOOL (^*editable)(id) = address("sABRecordIsEditable");
	CHECK(isEntry && !(*isEntry)(@"no entry") && readOnly && !(*readOnly)(nil) && editable && (*editable)(nil));
}

int main(void)
{
	@autoreleasepool {
		checkClasses();
		checkLabels();
		checkFunctions();
		checkBlocks();
		checkUndo();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
