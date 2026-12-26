// Copyright (C) 2026 Darling Developers
//
// Guest test: BSAuditToken (secure coding, equality, copy), BSObjCProtocol stub forwarding,
// BSProcessHandle, and BSSetMainThreadPriorityFixedForUI.
#import <BaseBoard/BaseBoard.h>
#include <stdio.h>
#include <unistd.h>

@interface BSObjCProtocol (DarlingStubTest)
+ (id)darlingStubClassProbe;
+ (id)darlingStubClassProbeWithArg:(id)arg second:(id)second;
- (id)darlingStubInstanceProbe;
- (id)darlingStubInstanceProbeWithArg:(id)arg second:(id)second;
@end

static int checkStubClass(Class linkedCls, NSString *name)
{
	int failures = 0;
	Class cls = NSClassFromString(name);
	if (linkedCls == Nil || cls != linkedCls) {
		printf("FAIL %s class lookup failed (%p, %p)\n", [name UTF8String], (void *)linkedCls, (void *)cls);
		return 1;
	}
	printf("PASS %s class resolved\n", [name UTF8String]);
	if ([cls respondsToSelector:@selector(darlingStubClassProbe)] ||
	    [cls respondsToSelector:@selector(darlingStubClassProbeWithArg:second:)]) {
		printf("FAIL %s class respondsToSelector unexpectedly YES\n", [name UTF8String]);
		failures++;
	}
	id inst = [[cls alloc] init];
	if (inst == nil) {
		printf("FAIL [[%s alloc] init] returned nil\n", [name UTF8String]);
		return failures + 1;
	}
	if ([inst respondsToSelector:@selector(darlingStubInstanceProbe)] ||
	    [inst respondsToSelector:@selector(darlingStubInstanceProbeWithArg:second:)]) {
		printf("FAIL %s instance respondsToSelector unexpectedly YES\n", [name UTF8String]);
		failures++;
	}
	id cRet = [cls performSelector:@selector(darlingStubClassProbe)];
	id cArgRet = [cls performSelector:@selector(darlingStubClassProbeWithArg:second:) withObject:@"a" withObject:@"b"];
	id iRet = [inst performSelector:@selector(darlingStubInstanceProbe)];
	id iArgRet = [inst performSelector:@selector(darlingStubInstanceProbeWithArg:second:) withObject:@"a" withObject:@"b"];
	if (cRet != nil || cArgRet != nil || iRet != nil || iArgRet != nil) {
		printf("FAIL %s stub forwarding returned non-nil (%p, %p, %p, %p)\n",
			[name UTF8String], (void *)cRet, (void *)cArgRet, (void *)iRet, (void *)iArgRet);
		failures++;
	} else {
		printf("PASS %s alloc/init and 0/2-arg stub forwarding\n", [name UTF8String]);
	}
	[inst release];
	return failures;
}

// Test-local writer of the archive shape runningboardd produces (class BSAuditToken, key _auditToken).
@interface NSObject (DarlingStubTest)
+ (id)darlingStubClassProbe;
- (id)darlingStubInstanceProbe;
@end

@interface FakeToken : NSObject <NSSecureCoding> { NSData *data; }
- (instancetype)initWithData:(NSData *)d;
@end
@implementation FakeToken
+ (BOOL)supportsSecureCoding { return YES; }
- (instancetype)initWithData:(NSData *)d { if ((self = [super init])) data = [d copy]; return self; }
- (instancetype)initWithCoder:(NSCoder *)c { return nil; }
- (void)encodeWithCoder:(NSCoder *)c { [c encodeObject:data forKey:@"_auditToken"]; }
@end

static BSAuditToken *decodeToken(NSData *bytes, NSData **reencoded)
{
	NSKeyedArchiver *a = [[NSKeyedArchiver alloc] initRequiringSecureCoding:YES];
	[a setClassName:@"BSAuditToken" forClass:[FakeToken class]];
	[a encodeObject:[[[FakeToken alloc] initWithData:bytes] autorelease] forKey:@"root"];
	[a finishEncoding];
	NSData *archive = [[[a encodedData] retain] autorelease];
	[a release];
	NSError *err = nil;
	NSKeyedUnarchiver *u = [[NSKeyedUnarchiver alloc] initForReadingFromData:archive error:&err];
	[u setRequiresSecureCoding:YES];
	BSAuditToken *t = [u decodeObjectOfClass:[BSAuditToken class] forKey:@"root"];
	[u finishDecoding];
	[u release];
	if (t && reencoded)
		*reencoded = [NSKeyedArchiver archivedDataWithRootObject:t requiringSecureCoding:YES error:&err];
	return t;
}

static int checkAuditToken(void)
{
	int failures = 0;
	unsigned char raw[32], other[32];
	for (int i = 0; i < 32; i++) { raw[i] = (unsigned char)(i + 1); other[i] = raw[i]; }
	other[31] ^= 1;
	NSData *rawData = [NSData dataWithBytes:raw length:32];
	BSAuditToken *a = decodeToken(rawData, NULL);
	BSAuditToken *b = decodeToken(rawData, NULL);
	BSAuditToken *c = decodeToken([NSData dataWithBytes:other length:32], NULL);
	BSAuditToken *bad = decodeToken([NSData dataWithBytes:raw length:31], NULL);
	NSData *again = nil;
	BSAuditToken *rt = decodeToken(rawData, &again);
	NSError *e2 = nil;
	BSAuditToken *back = again ? [NSKeyedUnarchiver unarchivedObjectOfClass:[BSAuditToken class] fromData:again error:&e2] : nil;
	struct { const char *name; BOOL ok; } checks[] = {
		{"decodes 32 bytes", a != nil && [a isKindOfClass:[BSAuditToken class]]},
		{"equal tokens isEqual+hash", [a isEqual:b] && [a hash] == [b hash]},
		{"different token not equal", c != nil && ![a isEqual:c]},
		{"31-byte data rejected", bad == nil},
		{"copy is equal", [[a copy] autorelease] != nil && [[[a copy] autorelease] isEqual:a]},
		{"supportsSecureCoding", [BSAuditToken supportsSecureCoding]},
		{"native archive round trip equal", rt != nil && [back isEqual:a]},
		{"unknown selector forwarded to nil", ![a respondsToSelector:@selector(darlingStubInstanceProbe)] && [a performSelector:@selector(darlingStubInstanceProbe)] == nil},
	};
	for (size_t i = 0; i < sizeof(checks) / sizeof(checks[0]); i++) {
		printf("%s BSAuditToken %s\n", checks[i].ok ? "PASS" : "FAIL", checks[i].name);
		failures += !checks[i].ok;
	}
	return failures;
}

static int checkProcessHandle(void)
{
	int failures = 0;
	Class cls = NSClassFromString(@"BSProcessHandle");
	NSString *expectedBid = [[NSBundle mainBundle] bundleIdentifier];
	NSString *expectedName = [[NSProcessInfo processInfo] processName];
	BSProcessHandle *h = [BSProcessHandle processHandle];
	BOOL bidOk = expectedBid == nil ? h.bundleIdentifier == nil : [h.bundleIdentifier isEqualToString:expectedBid];
	struct { const char *name; BOOL ok; } checks[] = {
		{"class lookup matches linked class", cls != Nil && cls == [BSProcessHandle class]},
		{"superclass is NSObject", [cls superclass] == [NSObject class]},
		{"does not conform to NSSecureCoding", ![cls conformsToProtocol:@protocol(NSSecureCoding)]},
		{"does not conform to NSCopying", ![cls conformsToProtocol:@protocol(NSCopying)]},
		{"respondsToSelector processHandle", [cls respondsToSelector:@selector(processHandle)]},
		{"+processHandle returns BSProcessHandle", h != nil && [h isKindOfClass:[BSProcessHandle class]]},
		{"pid matches getpid()", h.pid == getpid()},
		{"name matches processName", expectedName == nil ? h.name == nil : [h.name isEqualToString:expectedName]},
		{"bundleIdentifier matches mainBundle", bidOk},
		{"class unknown selector forwarded to nil", ![cls respondsToSelector:@selector(darlingStubClassProbe)] && [cls performSelector:@selector(darlingStubClassProbe)] == nil},
		{"instance unknown selector forwarded to nil", h != nil && ![h respondsToSelector:@selector(darlingStubInstanceProbe)] && [h performSelector:@selector(darlingStubInstanceProbe)] == nil},
	};
	for (size_t i = 0; i < sizeof(checks) / sizeof(checks[0]); i++) {
		printf("%s BSProcessHandle %s\n", checks[i].ok ? "PASS" : "FAIL", checks[i].name);
		failures += !checks[i].ok;
	}
	BSSetMainThreadPriorityFixedForUI(NO);
	BSSetMainThreadPriorityFixedForUI(YES);
	printf("PASS BSSetMainThreadPriorityFixedForUI callable\n");
	return failures;
}

int main(void)
{
	@autoreleasepool {
		int failures = 0;
		failures += checkAuditToken();
		failures += checkStubClass([BSObjCProtocol class], @"BSObjCProtocol");
		failures += checkProcessHandle();
		printf("%d failure(s)\n", failures);
		return failures == 0 ? 0 : 1;
	}
}
