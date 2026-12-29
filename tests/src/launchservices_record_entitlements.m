// CFLAGS: -fobjc-arc -framework Foundation -framework CoreServices
/* -[LSBundleRecord entitlements], as it behaves on macOS 26.7.3: the entitlements that copies of this program are
 * signed with inside applications, checked for their class. The copies are not run. */
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <spawn.h>
#include <stdio.h>
#include <sys/wait.h>

@interface NSObject (Record)
- (instancetype)initWithURL:(NSURL *)url allowPlaceholder:(BOOL)allowPlaceholder error:(NSError **)error;
- (id)entitlements;
- (id)objectForKey:(NSString *)key ofClass:(Class)valueClass;
@end

extern char **environ;
static int failures;
#define CHECK(...) do { int ok = !!(__VA_ARGS__); printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)

/* The record of a new application whose program is signed with these entitlements. */
static id signedRecord(NSString *folder, NSString *name, NSDictionary *entitlements)
{
	NSFileManager *files = [NSFileManager defaultManager];
	NSString *application = [folder stringByAppendingPathComponent:name], *program = [application stringByAppendingPathComponent:@"Contents/MacOS/record"], *plist = [folder stringByAppendingPathComponent:@"entitlements.plist"];
	[files createDirectoryAtPath:program.stringByDeletingLastPathComponent withIntermediateDirectories:YES attributes:nil error:NULL];
	[files copyItemAtPath:[NSBundle mainBundle].executablePath toPath:program error:NULL];
	[@{ @"CFBundleIdentifier" : [@"org.example." stringByAppendingString:name], @"CFBundleExecutable" : @"record", @"CFBundlePackageType" : @"APPL" }
	    writeToFile:[application stringByAppendingPathComponent:@"Contents/Info.plist"] atomically:YES];
	[entitlements writeToFile:plist atomically:YES];

	char *plain[] = { "codesign", "-f", "-s", "-", (char *)program.fileSystemRepresentation, NULL };
	char *entitled[] = { "codesign", "-f", "-s", "-", "--entitlements", (char *)plist.fileSystemRepresentation, (char *)program.fileSystemRepresentation, NULL };
	pid_t pid;
	int status = -1;
	CHECK(posix_spawn(&pid, "/usr/bin/codesign", NULL, NULL, entitlements ? entitled : plain, environ) == 0 && waitpid(pid, &status, 0) == pid && status == 0);
	return [[objc_getClass("LSApplicationRecord") alloc] initWithURL:[NSURL fileURLWithPath:application] allowPlaceholder:NO error:NULL];
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		NSString *folder = [NSTemporaryDirectory() stringByAppendingPathComponent:[NSUUID UUID].UUIDString];
		id record = signedRecord(folder, @"Entitled.app", @{ @"org.example.right" : @YES, @"org.example.name" : @"yes" }), list = [record entitlements];
		CHECK([[list objectForKey:@"org.example.right" ofClass:[NSNumber class]] isEqual:@YES]);
		CHECK([[list objectForKey:@"org.example.name" ofClass:[NSString class]] isEqual:@"yes"]);
		CHECK([list objectForKey:@"org.example.name" ofClass:[NSNumber class]] == nil);
		CHECK([[list objectForKey:@"org.example.name" ofClass:Nil] isEqual:@"yes"]);
		CHECK([list objectForKey:@"org.example.missing" ofClass:[NSString class]] == nil);
		CHECK([record entitlements] == list);

		list = [signedRecord(folder, @"Plain.app", nil) entitlements];
		CHECK(list != nil && [list objectForKey:@"org.example.name" ofClass:Nil] == nil);
		[[NSFileManager defaultManager] removeItemAtPath:folder error:NULL];
		printf("%d failures\n", failures);
		return failures != 0;
	}
}
