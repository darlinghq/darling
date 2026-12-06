// Copyright (C) 2026 Lubos Dolezel
// An Objective-C program for 32-bit PowerPC, built for Mac OS X 10.5: a class of its own, derived from NSObject, whose
// methods print through Foundation (NSLog, and printf of an NSString).
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <string.h>

@interface Greeter : NSObject {
	NSString* name;
}
- (id)initWithName:(NSString*)aName;
- (NSString*)greeting;
@end

@implementation Greeter
- (id)initWithName:(NSString*)aName
{
	if ((self = [super init]) != nil)
		name = [aName copy];
	return self;
}

- (void)dealloc
{
	[name release];
	[super dealloc];
}

- (NSString*)greeting
{
	return [NSString stringWithFormat:@"hello from %@, %d", name, 42];
}
@end

int main(int argc, char** argv)
{
	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
	Greeter* greeter = [[Greeter alloc] initWithName:@"ppc"];
	NSString* greeting = [greeter greeting];
	NSLog(@"%@", greeting);
	printf("%s\n", [greeting UTF8String]);
	int ok = strcmp([greeting UTF8String], "hello from ppc, 42") == 0 && [greeter isKindOfClass:[NSObject class]];
	[greeter release];
	[pool release];
	printf("%s\n", ok ? "PASS" : "FAIL");
	return ok ? 0 : 1;
}
