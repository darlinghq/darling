// CFLAGS: -fobjc-arc -framework Foundation -framework CoreServices
/* +[LSBundleRecord bundleRecordForCurrentProcess], as it behaves on macOS 26.7.3: nil for this program, and the
 * application's record when a copy of it runs inside an application. */
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <spawn.h>
#include <stdio.h>
#include <sys/wait.h>

@interface NSObject (Record)
+ (id)bundleRecordForCurrentProcess;
- (NSString *)bundleIdentifier;
- (NSString *)bundleVersion;
- (NSURL *)URL;
@end

extern char **environ;
static int failures;
#define CHECK(...) do { int ok = !!(__VA_ARGS__); printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		Class class = objc_getClass("LSBundleRecord");
		id record = [class bundleRecordForCurrentProcess];
		if (argc > 1) {
			CHECK([record isMemberOfClass:objc_getClass("LSApplicationRecord")]);
			CHECK([[record bundleIdentifier] isEqual:@"org.example.record"] && [[record bundleVersion] isEqual:@"12.3"]);
			CHECK([[[record URL] path].lastPathComponent isEqual:@"Record.app"]);
			id another = [class bundleRecordForCurrentProcess];
			CHECK(another != record && [another isEqual:record]);
			return failures != 0;
		}

		CHECK(class != Nil && record == nil);
		NSFileManager *files = [NSFileManager defaultManager];
		NSString *folder = [NSTemporaryDirectory() stringByAppendingPathComponent:[NSUUID UUID].UUIDString];
		NSString *contents = [folder stringByAppendingPathComponent:@"Record.app/Contents"], *program = [contents stringByAppendingPathComponent:@"MacOS/record"];
		[files createDirectoryAtPath:program.stringByDeletingLastPathComponent withIntermediateDirectories:YES attributes:nil error:NULL];
		[files copyItemAtPath:[NSBundle mainBundle].executablePath toPath:program error:NULL];
		[@{ @"CFBundleIdentifier" : @"org.example.record", @"CFBundleExecutable" : @"record", @"CFBundleVersion" : @"12.3", @"CFBundlePackageType" : @"APPL" }
		    writeToFile:[contents stringByAppendingPathComponent:@"Info.plist"] atomically:YES];
		pid_t pid;
		int status = -1;
		char *arguments[] = { (char *)program.fileSystemRepresentation, "bundled", NULL };
		CHECK(posix_spawn(&pid, arguments[0], NULL, NULL, arguments, environ) == 0 && waitpid(pid, &status, 0) == pid && status == 0);
		[files removeItemAtPath:folder error:NULL];
		printf("%d failures\n", failures);
		return failures != 0;
	}
}
