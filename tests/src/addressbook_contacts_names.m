// CFLAGS: -framework Foundation -framework AddressBook -fno-objc-arc
//
// Private AddressBook names that Contacts links. Also passes on macOS 26.7.3 with an English user.
// Prints PASS, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <pthread.h>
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

#ifdef DARLING
static int gUndoSubDeallocs = 0;

static void undoSubDeallocIMP(id self, SEL _cmd)
{
	gUndoSubDeallocs++;
	struct objc_super sup = { self, class_getSuperclass(object_getClass(self)) };
	((void (*)(struct objc_super *, SEL))objc_msgSendSuper)(&sup, _cmd);
}
#endif

static void checkUndo(void)
{
	Class cls = objc_getClass("ABUndoManager");
	CHECK(cls != Nil);
	if (!cls)
		return;

	NSUndoManager *undo = [[cls new] autorelease];
	UndoTarget *target = [[UndoTarget new] autorelease];
	target.name = @"new";
	[[undo prepareWithInvocationTarget: target] setName: @"old"];
	CHECK([undo canUndo]);
	[undo undo];
	CHECK([target.name isEqual: @"old"]);

	NSUndoManager *made1 = ((id (*)(id, SEL))objc_msgSend)(cls, sel_registerName("makeUndoManager"));
	NSUndoManager *made2 = ((id (*)(id, SEL))objc_msgSend)(cls, sel_registerName("makeUndoManager"));
	CHECK(made1 != nil && [made1 isKindOfClass: cls]);
	CHECK(made2 != nil && [made2 isKindOfClass: cls] && made2 != made1);
	target.name = @"after";
	[made1 beginUndoGrouping];
	[[made1 prepareWithInvocationTarget: target] setName: @"before"];
	[made1 endUndoGrouping];
	CHECK([made1 canUndo] && ![made2 canUndo]);
	[made1 undo];
	CHECK([target.name isEqual: @"before"]);

#ifdef DARLING
	Class subCls = objc_allocateClassPair(cls, "TestABUndoManagerSub", 0);
	CHECK(subCls != Nil);
	if (subCls != Nil) {
		CHECK(class_addMethod(subCls, sel_registerName("dealloc"), (IMP)undoSubDeallocIMP, "v@:"));
		objc_registerClassPair(subCls);
		gUndoSubDeallocs = 0;
		@autoreleasepool {
			NSUndoManager *subMade = ((id (*)(id, SEL))objc_msgSend)(subCls, sel_registerName("makeUndoManager"));
			CHECK(subMade != nil && [subMade isKindOfClass: subCls]);
			// Darling's NSUndoManager init registers a run-loop perform then clears _performRegistered.
			[subMade setGroupsByEvent: NO];
			if (subMade)
				[[NSRunLoop currentRunLoop] cancelPerformSelectorsWithTarget: subMade];
			CHECK(gUndoSubDeallocs == 0);
		}
		CHECK(gUndoSubDeallocs == 1);
	}
#endif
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

struct RepoRaceGate {
	Class cls;
	pthread_mutex_t lock;
	pthread_cond_t cond;
	int ready;
	int go;
};

static void *sharedRepoThread(void *arg)
{
	struct RepoRaceGate *gate = (struct RepoRaceGate *)arg;
	pthread_mutex_lock(&gate->lock);
	gate->ready++;
	pthread_cond_broadcast(&gate->cond);
	while (!gate->go)
		pthread_cond_wait(&gate->cond, &gate->lock);
	pthread_mutex_unlock(&gate->lock);

	id res = nil;
	@autoreleasepool {
		res = [((id (*)(id, SEL))objc_msgSend)(gate->cls, sel_registerName("sharedRepository")) retain];
	}
	return (void *)res;
}

#ifdef DARLING
static void *sharedRepoNoPoolThread(void *arg)
{
	Class cls = (Class)arg;
	return (void *)[((id (*)(id, SEL))objc_msgSend)(cls, sel_registerName("sharedRepository")) retain];
}
#endif

static void checkAccountRepository(void)
{
	Class cls = objc_getClass("ABAccountRepository");
	CHECK(cls != Nil);
	if (!cls)
		return;

	struct RepoRaceGate gate = { cls, PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, 0, 0 };
	pthread_t threads[4];
	int created[4] = { 0, 0, 0, 0 };
	int expected = 0;
	for (int i = 0; i < 4; i++) {
		created[i] = (pthread_create(&threads[i], NULL, sharedRepoThread, &gate) == 0);
		CHECK(created[i]);
		if (created[i])
			expected++;
	}

	pthread_mutex_lock(&gate.lock);
	while (gate.ready < expected)
		pthread_cond_wait(&gate.cond, &gate.lock);
	gate.go = 1;
	pthread_cond_broadcast(&gate.cond);
	pthread_mutex_unlock(&gate.lock);

	id results[4] = { nil, nil, nil, nil };
	for (int i = 0; i < 4; i++) {
		if (!created[i])
			continue;
		void *res = NULL;
		CHECK(pthread_join(threads[i], &res) == 0);
		results[i] = (id)res;
	}
	pthread_cond_destroy(&gate.cond);
	pthread_mutex_destroy(&gate.lock);

	id repo = ((id (*)(id, SEL))objc_msgSend)(cls, sel_registerName("sharedRepository"));
	CHECK(repo != nil && [repo isKindOfClass: cls]);
	for (int i = 0; i < 4; i++) {
		if (created[i]) {
			CHECK(results[i] != nil && results[i] == repo);
			[results[i] release];
		}
	}
	if (!repo)
		return;

	CHECK(((id (*)(id, SEL))objc_msgSend)(cls, sel_registerName("sharedRepository")) == repo);

	NSArray *all = ((id (*)(id, SEL))objc_msgSend)(repo, sel_registerName("allAccounts"));
	NSArray *enabled = ((id (*)(id, SEL))objc_msgSend)(repo, sel_registerName("enabledAccounts"));
	CHECK([all isKindOfClass: [NSArray class]]);
	CHECK([enabled isKindOfClass: [NSArray class]]);

#ifdef DARLING
	CHECK([all count] == 0 && [enabled count] == 0);
	id unknownInst = ((id (*)(id, SEL))objc_msgSend)(repo, sel_registerName("_darlingUnknownAccountRepoSelector"));
	CHECK(unknownInst == nil);
	id unknownCls = ((id (*)(id, SEL))objc_msgSend)(cls, sel_registerName("_darlingUnknownAccountRepoClassSelector"));
	CHECK(unknownCls == nil);

	pthread_t noPoolThread;
	if (pthread_create(&noPoolThread, NULL, sharedRepoNoPoolThread, cls) == 0) {
		void *noPoolRes = NULL;
		CHECK(pthread_join(noPoolThread, &noPoolRes) == 0);
		CHECK((id)noPoolRes == repo);
		[(id)noPoolRes release];
	} else {
		CHECK(0);
	}
#endif
}

static void checkStateSaving(void)
{
	Protocol *proto = objc_getProtocol("ABBookStateSaving");
	CHECK(proto != NULL);
	if (!proto)
		return;
	const char *const names[] = { "ABGroupListController", "ABPersonListController" };
	for (size_t i = 0; i < sizeof(names) / sizeof(*names); i++) {
		Class cls = objc_getClass(names[i]);
		if (cls == Nil || ![cls conformsToProtocol: proto]) {
			printf("FAIL %s: does not conform to ABBookStateSaving\n", names[i]);
			failures++;
		}
	}
}

int main(void)
{
	@autoreleasepool {
		checkClasses();
		checkStateSaving();
		checkAccountRepository();
		checkLabels();
		checkFunctions();
		checkBlocks();
		checkUndo();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
