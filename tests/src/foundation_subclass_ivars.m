// Subclasses of Foundation classes with instance variables of their own, filled with a pattern, then driven through
// the superclass's behaviour: none of the pattern may change, and the superclass must keep working. On the legacy
// (i386) ABI a subclass's instance variables sit at offsets built from the superclass's instance size, so a superclass
// that keeps more state inline than the macOS class would overwrite them.
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

#define WORDS 32
#define PATTERN(i) (0x5a5a0000u + (i))
#define GUARDED(cls, super) \
	@interface cls : super { @public unsigned int guard[WORDS]; } @end \
	@implementation cls @end
#define FILL(o) do { for (int i_ = 0; i_ < WORDS; i_++) (o)->guard[i_] = PATTERN(i_); } while (0)
#define INTACT(o) do { for (int i_ = 0; i_ < WORDS; i_++) \
		CHECK((o)->guard[i_] == PATTERN(i_), "%s: subclass word %d changed", class_getName([(o) class]), i_); } while (0)

@interface GuardThread : NSThread { @public unsigned int guard[WORDS]; int ran; } @end
@implementation GuardThread
- (void)main
{
	ran = [NSThread currentThread] == self ? 1 : -1;
	[[self threadDictionary] setObject:@"value" forKey:@"key"];
	[self setName:@"guarded"];
}
@end

GUARDED(GuardOperation, NSOperation)
GUARDED(GuardQueue, NSOperationQueue)
GUARDED(GuardLock, NSLock)
GUARDED(GuardRecursiveLock, NSRecursiveLock)
GUARDED(GuardCondition, NSCondition)
GUARDED(GuardConditionLock, NSConditionLock)
GUARDED(GuardDistributedLock, NSDistributedLock)
GUARDED(GuardCache, NSCache)
GUARDED(GuardParser, NSXMLParser)
GUARDED(GuardUndoManager, NSUndoManager)
GUARDED(GuardFileManager, NSFileManager)
GUARDED(GuardDateInterval, NSDateInterval)
GUARDED(GuardURLComponents, NSURLComponents)
GUARDED(GuardProgress, NSProgress)
GUARDED(GuardTransform, NSAffineTransform)
GUARDED(GuardMeasurementFormatter, NSMeasurementFormatter)
GUARDED(GuardNameComponents, NSPersonNameComponents)
GUARDED(GuardNameFormatter, NSPersonNameComponentsFormatter)
GUARDED(GuardNotification, NSUserNotification)
GUARDED(GuardChallenge, NSURLAuthenticationChallenge)
GUARDED(GuardArchiver, NSArchiver)
GUARDED(GuardPredicate, NSPredicate)

@interface GuardProtocol : NSURLProtocol { @public unsigned int guard[WORDS]; } @end
@implementation GuardProtocol
+ (BOOL)canInitWithRequest:(NSURLRequest *)request { return YES; }
+ (NSURLRequest *)canonicalRequestForRequest:(NSURLRequest *)request { return request; }
- (void)startLoading {}
- (void)stopLoading {}
@end

@interface Target : NSObject { @public NSInteger value; } @end
@implementation Target
- (void)add:(NSNumber *)n { value += [n integerValue]; }
@end

static void testThread(void)
{
	GuardThread *t = [[GuardThread alloc] init];
	FILL(t);
	[t setStackSize:1 << 20];
	[t setThreadPriority:0.5];
	[t start];
	for (int i = 0; i < 500 && ![t isFinished]; i++)
		usleep(10000);
	CHECK([t isFinished] && t->ran == 1, "thread did not run (%d)", t->ran);
	CHECK([[t name] isEqualToString:@"guarded"], "thread name");
	CHECK([[[t threadDictionary] objectForKey:@"key"] isEqual:@"value"], "thread dictionary");
	CHECK([t stackSize] == 1 << 20, "stack size");
	INTACT(t);
	[t release];

	// a thread driven by performSelector:onThread:
	GuardThread *c = (GuardThread *)[[GuardThread alloc] initWithTarget:[NSNull null] selector:@selector(description) object:nil];
	FILL(c);
	[c cancel];
	CHECK([c isCancelled], "cancel");
	INTACT(c);
	[c release];
}

static void testOperations(void)
{
	GuardQueue *q = [[GuardQueue alloc] init];
	FILL(q);
	[q setName:@"queue"];
	[q setMaxConcurrentOperationCount:4];
	__block int count = 0;
	NSLock *lock = [[NSLock alloc] init];
	NSMutableArray *ops = [NSMutableArray array];
	for (int i = 0; i < 16; i++) {
		GuardOperation *op = [[[GuardOperation alloc] init] autorelease];
		FILL(op);
		[op setCompletionBlock:^{ [lock lock]; count++; [lock unlock]; }];
		[ops addObject:op];
		[q addOperation:op];
	}
	[q addOperationWithBlock:^{}];
	[q waitUntilAllOperationsAreFinished];
	for (GuardOperation *op in ops) {
		CHECK([op isFinished], "operation not finished");
		INTACT(op);
	}
	CHECK([[q name] isEqualToString:@"queue"] && [q maxConcurrentOperationCount] == 4, "queue properties");
	[q setSuspended:YES];
	CHECK([q isSuspended], "suspend");
	[q setSuspended:NO];
	INTACT(q);
	[q release];
	[lock release];
}

static void testLocks(void)
{
	GuardLock *lock = [[GuardLock alloc] init];
	GuardRecursiveLock *rec = [[GuardRecursiveLock alloc] init];
	GuardCondition *cond = [[GuardCondition alloc] init];
	GuardConditionLock *cl = [[GuardConditionLock alloc] initWithCondition:1];
	GuardDistributedLock *dl = [[GuardDistributedLock alloc] initWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:@"guard-lock"]];
	FILL(lock); FILL(rec); FILL(cond); FILL(cl); FILL(dl);
	__block int counter = 0, recursiveCounter = 0;
	__block BOOL ready = NO;
	NSOperationQueue *q = [[NSOperationQueue alloc] init];
	for (int i = 0; i < 4; i++) {
		[q addOperationWithBlock:^{
			for (int j = 0; j < 2000; j++) {
				[lock lock]; counter++; [lock unlock];
				[rec lock]; [rec lock]; recursiveCounter++; [rec unlock]; [rec unlock];
			}
			[cond lock];
			while (!ready)
				[cond wait];
			[cond unlock];
		}];
	}
	usleep(50000);
	[cond lock];
	ready = YES;
	[cond broadcast];
	[cond unlock];
	[q waitUntilAllOperationsAreFinished];
	CHECK(counter == 8000 && recursiveCounter == 8000, "counters %d %d", counter, recursiveCounter);
	CHECK([lock tryLock], "tryLock");
	[lock setName:@"l"];
	[lock unlock];
	CHECK([[lock name] isEqualToString:@"l"], "lock name");
	CHECK([cl condition] == 1 && [cl tryLockWhenCondition:1], "condition lock");
	[cl unlockWithCondition:2];
	CHECK([cl condition] == 2, "condition");
	[dl tryLock];
	[dl unlock];
	INTACT(lock); INTACT(rec); INTACT(cond); INTACT(cl); INTACT(dl);
	[lock release]; [rec release]; [cond release]; [cl release]; [dl release]; [q release];
}

static void testOthers(void)
{
	GuardCache *cache = [[GuardCache alloc] init];
	FILL(cache);
	[cache setName:@"c"];
	[cache setCountLimit:8];
	for (int i = 0; i < 20; i++)
		[cache setObject:@"v" forKey:[NSNumber numberWithInt:i]];
	CHECK([cache objectForKey:[NSNumber numberWithInt:19]] != nil && [cache countLimit] == 8, "cache");
	[cache removeAllObjects];
	INTACT(cache);
	[cache release];

	GuardParser *parser = [[GuardParser alloc] initWithData:[@"<a x='1'><b>t</b></a>" dataUsingEncoding:NSUTF8StringEncoding]];
	FILL(parser);
	CHECK([parser parse] && [parser parserError] == nil, "parse");
	INTACT(parser);
	[parser release];

	GuardUndoManager *undo = [[GuardUndoManager alloc] init];
	FILL(undo);
	Target *target = [[Target alloc] init];
	[undo setGroupsByEvent:NO];
	[undo beginUndoGrouping];
	[undo registerUndoWithTarget:target selector:@selector(add:) object:@3];
	[undo setActionName:@"add"];
	[undo endUndoGrouping];
	CHECK([undo canUndo] && [[undo undoActionName] isEqualToString:@"add"], "undo state");
	[undo undo];
	CHECK(target->value == 3 && [undo canRedo] == NO, "undo ran (%ld)", (long)target->value);
	INTACT(undo);
	[undo release];
	[target release];

	GuardFileManager *fm = [[GuardFileManager alloc] init];
	FILL(fm);
	[fm setDelegate:(id)@"delegate"];
	CHECK([[fm delegate] isEqual:@"delegate"], "file manager delegate");
	[fm setDelegate:nil];
	CHECK([fm fileExistsAtPath:@"/"], "file exists");
	INTACT(fm);
	[fm release];

	NSDate *start = [NSDate dateWithTimeIntervalSinceReferenceDate:100];
	GuardDateInterval *interval = [[GuardDateInterval alloc] initWithStartDate:start duration:5];
	FILL(interval);
	CHECK([interval duration] == 5 && [[interval startDate] isEqual:start], "date interval");
	GuardDateInterval *copy = [interval copy];
	CHECK([copy duration] == 5, "date interval copy");
	[copy release];
	INTACT(interval);
	[interval release];

	GuardURLComponents *components = [[GuardURLComponents alloc] init];
	FILL(components);
	[components setScheme:@"http"];
	[components setHost:@"example.com"];
	[components setPath:@"/a"];
	CHECK([[[components URL] absoluteString] isEqualToString:@"http://example.com/a"], "URL components");
	INTACT(components);
	[components release];

	GuardProgress *progress = [[GuardProgress alloc] initWithParent:nil userInfo:nil];
	FILL(progress);
	[progress setTotalUnitCount:10];
	[progress setCompletedUnitCount:5];
	CHECK([progress fractionCompleted] == 0.5, "progress fraction");
	[progress cancel];
	CHECK([progress isCancelled], "progress cancel");
	INTACT(progress);
	[progress release];

	GuardTransform *transform = [[GuardTransform alloc] init];
	FILL(transform);
	[transform translateXBy:2 yBy:3];
	[transform scaleBy:2];
	NSPoint p = [transform transformPoint:NSMakePoint(1, 1)];
	CHECK(p.x == 4 && p.y == 5, "transform %f %f", p.x, p.y);
	[transform invert];
	p = [transform transformPoint:p];
	CHECK(p.x == 1 && p.y == 1, "inverse transform %f %f", p.x, p.y);
	INTACT(transform);
	[transform release];

	GuardMeasurementFormatter *mf = [[GuardMeasurementFormatter alloc] init];
	FILL(mf);
	[mf setUnitStyle:NSFormattingUnitStyleLong];
	CHECK([mf unitStyle] == NSFormattingUnitStyleLong, "unit style");
	INTACT(mf);
	[mf release];

	GuardNameComponents *name = [[GuardNameComponents alloc] init];
	FILL(name);
	[name setGivenName:@"Ada"];
	[name setFamilyName:@"Lovelace"];
	GuardNameFormatter *nf = [[GuardNameFormatter alloc] init];
	FILL(nf);
	CHECK([[nf stringFromPersonNameComponents:name] rangeOfString:@"Ada"].location != NSNotFound, "name format");
	CHECK([[name givenName] isEqualToString:@"Ada"], "given name");
	INTACT(name);
	INTACT(nf);
	[nf release];
	[name release];

	GuardNotification *note = [[GuardNotification alloc] init];
	FILL(note);
	[note setTitle:@"t"];
	[note setHasActionButton:YES];
	CHECK([[note title] isEqualToString:@"t"] && [note hasActionButton], "notification");
	INTACT(note);
	[note release];

	NSURL *url = [NSURL URLWithString:@"http://example.com/"];
	NSURLResponse *response = [[[NSURLResponse alloc] initWithURL:url MIMEType:@"text/plain" expectedContentLength:0 textEncodingName:nil] autorelease];
	// NSCachedURLResponse refuses to be subclassed here, so only the class itself
	NSCachedURLResponse *cached = [[NSCachedURLResponse alloc] initWithResponse:response data:[NSData data]];
	CHECK([[[cached response] URL] isEqual:url] && [cached data] != nil, "cached response");
	[cached release];

	NSURLProtectionSpace *space = [[[NSURLProtectionSpace alloc] initWithHost:@"example.com" port:80 protocol:@"http" realm:@"r" authenticationMethod:NSURLAuthenticationMethodDefault] autorelease];
	GuardChallenge *challenge = [[GuardChallenge alloc] initWithProtectionSpace:space proposedCredential:nil previousFailureCount:2 failureResponse:nil error:nil sender:nil];
	FILL(challenge);
	CHECK([challenge previousFailureCount] == 2 && [challenge protectionSpace] == space, "challenge");
	INTACT(challenge);
	[challenge release];

	NSURLRequest *request = [NSURLRequest requestWithURL:url];
	GuardProtocol *protocol = [[GuardProtocol alloc] initWithRequest:request cachedResponse:nil client:nil];
	FILL(protocol);
	CHECK([[protocol request] isEqual:request], "protocol request");
	[protocol startLoading];
	[protocol stopLoading];
	INTACT(protocol);
	[protocol release];

	NSMutableData *archive = [NSMutableData data];
	GuardArchiver *archiver = [[GuardArchiver alloc] initForWritingWithMutableData:archive];
	FILL(archiver);
	[archiver encodeRootObject:@[ @"a", @"b" ]];
	INTACT(archiver);
	CHECK(([[NSUnarchiver unarchiveObjectWithData:archive] isEqual:@[ @"a", @"b" ]]), "archive");
	[archiver release];

	NSPredicate *predicate = [NSPredicate predicateWithFormat:@"SELF > 2 AND SELF < 9"];
	CHECK([predicate evaluateWithObject:@5] && ![predicate evaluateWithObject:@1], "predicate");
}

// the extras of one object are created on first use: from several threads at once
static void testFirstUseRace(void)
{
	for (int round = 0; round < 200; round++) {
		GuardProgress *progress = [[GuardProgress alloc] init];
		NSOperationQueue *q = [[NSOperationQueue alloc] init];
		for (int i = 0; i < 4; i++)
			[q addOperationWithBlock:^{ [progress localizedDescription]; }];
		[q waitUntilAllOperationsAreFinished];
		[q release];
		[progress release];
	}
}

int main(void)
{
	@autoreleasepool {
		testThread();
		testOperations();
		testLocks();
		testOthers();
		testFirstUseRace();
		printf("%d failures\n", failures);
		return failures != 0;
	}
}
