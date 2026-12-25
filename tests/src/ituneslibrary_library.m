// CFLAGS: -DDARLING=1 -framework Foundation -framework iTunesLibrary
//
// The iTunes library with no content: every initializer and factory gives an
// empty library and leaves the error alone. The checks under DARLING describe
// Darling, not a Mac with a music library; on a Mac no library is opened, so
// that no privacy prompt appears.

#import <Foundation/Foundation.h>
#import <iTunesLibrary/iTunesLibrary.h>
#import <objc/runtime.h>
#include <stdio.h>

static int failures = 0;
#define expect(cond) do { int ok_ = (cond) ? 1 : 0; printf("%s: %s\n", ok_ ? "PASS" : "FAIL", #cond); if (!ok_) failures++; } while (0)

#ifdef DARLING
static NSError *sentinel;
static int designated = 0;
static int bothDesignated = 0;

@interface CountingLibrary : ITLibrary
@end

@implementation CountingLibrary
- (instancetype)initWithAPIVersion:(NSString *)version options:(ITLibInitOptions)options error:(NSError **)error
{
	designated++;
	return [super initWithAPIVersion:version options:options error:error];
}
@end

@interface InitLibrary : ITLibrary
@end

@implementation InitLibrary
- (instancetype)init
{
	return [super initWithAPIVersion:@"1.0" error:NULL];
}
@end

@interface BothLibrary : ITLibrary
@end

@implementation BothLibrary
- (instancetype)init
{
	// The header makes -init unavailable, so [super init] would not compile.
	IMP base = class_getMethodImplementation([ITLibrary class], @selector(init));
	return ((id (*)(id, SEL))base)(self, @selector(init));
}

- (instancetype)initWithAPIVersion:(NSString *)version options:(ITLibInitOptions)options error:(NSError **)error
{
	bothDesignated++;
	return [super initWithAPIVersion:version options:options error:error];
}
@end

static void expectEmpty(ITLibrary *library)
{
	expect([library isKindOfClass:[ITLibrary class]]);
	expect([library allMediaItems] != nil && [[library allMediaItems] count] == 0);
	expect([library allPlaylists] != nil && [[library allPlaylists] count] == 0);
	expect([library mediaFolderLocation] == nil);
	expect([library artworkForMediaFile:[NSURL fileURLWithPath:@"/no-such-file.mp3"]] == nil);
	expect([library reloadData] == YES);
	[library unloadData];
	expect([[library allMediaItems] count] == 0);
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
		sentinel = [NSError errorWithDomain:@"sentinel" code:1 userInfo:nil];
		NSError *error = sentinel;
		ITLibrary *library = [ITLibrary libraryWithAPIVersion:@"1.0" error:&error];
		expectEmpty(library);
		expect(error == sentinel);
		library = [ITLibrary libraryWithAPIVersion:@"1.0" options:0 error:&error];
		expectEmpty(library);
		expect(error == sentinel);
		library = [[[ITLibrary alloc] initWithAPIVersion:@"1.0" error:&error] autorelease];
		expectEmpty(library);
		expect(error == sentinel);
		library = [[[ITLibrary alloc] initWithAPIVersion:@"1.0" options:0 error:&error] autorelease];
		expectEmpty(library);
		expect(error == sentinel);
		expectEmpty([ITLibrary libraryWithAPIVersion:@"1.0" error:NULL]);
		expectEmpty([[[ITLibrary alloc] performSelector:@selector(init)] autorelease]);
		NSString *noVersion = nil;
		library = [ITLibrary libraryWithAPIVersion:noVersion error:&error];
		expectEmpty(library);
		expect(error == sentinel);
		library = [ITLibrary libraryWithAPIVersion:@"" error:&error];
		expectEmpty(library);
		expect(error == sentinel);

		library = [[[CountingLibrary alloc] initWithAPIVersion:@"1.0" error:&error] autorelease];
		expectEmpty(library);
		expect(error == sentinel);
		expect(designated == 1);
		library = [CountingLibrary libraryWithAPIVersion:@"1.0" error:&error];
		expectEmpty(library);
		expect(error == sentinel);
		expect([library isKindOfClass:[CountingLibrary class]] && designated == 2);
		library = [CountingLibrary libraryWithAPIVersion:@"1.0" options:0 error:&error];
		expectEmpty(library);
		expect(error == sentinel);
		expect([library isKindOfClass:[CountingLibrary class]] && designated == 3);
		library = [[[CountingLibrary alloc] performSelector:@selector(init)] autorelease];
		expectEmpty(library);
		expect([library isKindOfClass:[CountingLibrary class]] && designated == 4);
		library = [[[InitLibrary alloc] performSelector:@selector(init)] autorelease];
		expect([library isKindOfClass:[InitLibrary class]]);
		library = [[[BothLibrary alloc] performSelector:@selector(init)] autorelease];
		expect([library isKindOfClass:[BothLibrary class]] && bothDesignated == 1);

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
