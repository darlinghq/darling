// CFLAGS: -DDARLING=1 -framework Foundation -framework iTunesLibrary
//
// Darling has no music library: every initializer and factory gives nil and an
// error. The checks under DARLING describe Darling, not a Mac with a music
// library; on a Mac no library is opened, so that no privacy prompt appears.

#import <Foundation/Foundation.h>
#import <iTunesLibrary/iTunesLibrary.h>
#include <stdio.h>

static int failures = 0;
#define expect(cond) do { int ok_ = (cond) ? 1 : 0; printf("%s: %s\n", ok_ ? "PASS" : "FAIL", #cond); if (!ok_) failures++; } while (0)

#ifdef DARLING
static int designated = 0;

@interface CountingLibrary : ITLibrary
@end

@implementation CountingLibrary
- (instancetype)initWithAPIVersion:(NSString *)version options:(ITLibInitOptions)options error:(NSError **)error
{
	designated++;
	return [super initWithAPIVersion:version options:options error:error];
}
@end

@interface BothLibrary : CountingLibrary
@end

@implementation BothLibrary
- (instancetype)init
{
	return [super init];
}
@end

// The error is the guess made in ITLibrary.m.
static void expectNoLibrary(ITLibrary *library, NSError *error)
{
	expect(library == nil);
	expect([[error domain] isEqualToString:NSCocoaErrorDomain] && [error code] == NSFileReadNoSuchFileError);
}
#endif

int main(void)
{
	@autoreleasepool {
		expect(ITLibInitOptionNone == 0 && ITLibInitOptionLazyLoadData == 1);
		expect([ITLibrary superclass] == [NSObject class]);
		expect([ITLibMediaEntity superclass] == [NSObject class]);
		expect([ITLibMediaItem superclass] == [ITLibMediaEntity class]);

		ITLibMediaItem *item = [[[ITLibMediaItem alloc] init] autorelease];
		expect(item != nil);
		expect([item valueForProperty:@"no such property"] == nil);

#ifdef DARLING
		NSError *error = nil;
		ITLibrary *library = [ITLibrary libraryWithAPIVersion:@"1.0" error:&error];
		expectNoLibrary(library, error);
		error = nil;
		library = [ITLibrary libraryWithAPIVersion:@"1.0" options:ITLibInitOptionLazyLoadData error:&error];
		expectNoLibrary(library, error);
		error = nil;
		library = [[[ITLibrary alloc] initWithAPIVersion:@"1.0" error:&error] autorelease];
		expectNoLibrary(library, error);
		error = nil;
		library = [[[ITLibrary alloc] initWithAPIVersion:@"1.0" options:ITLibInitOptionNone error:&error] autorelease];
		expectNoLibrary(library, error);
		expect([ITLibrary libraryWithAPIVersion:@"1.0" error:NULL] == nil);
		expect([[[ITLibrary alloc] init] autorelease] == nil);

		error = nil;
		library = [CountingLibrary libraryWithAPIVersion:@"1.0" error:&error];
		expectNoLibrary(library, error);
		expect(designated == 1);
		expect([[[CountingLibrary alloc] init] autorelease] == nil && designated == 2);
		expect([[[BothLibrary alloc] init] autorelease] == nil && designated == 3);

		__block int calls = 0;
		void (^count)(NSString *, id, BOOL *) = ^(NSString *property, id value, BOOL *stop) { calls++; };
		[item enumerateValuesForProperties:nil usingBlock:count];
		[item enumerateValuesExceptForProperties:nil usingBlock:count];
		expect(calls == 0);
		void (^noBlock)(NSString *, id, BOOL *) = nil;
		[item enumerateValuesForProperties:nil usingBlock:noBlock];
		[item enumerateValuesExceptForProperties:nil usingBlock:noBlock];
#endif
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
