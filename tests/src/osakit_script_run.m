// OSAScript: compiling and running scripts and their handlers, error dictionaries, and storing and loading compiled data.
// The program passes unchanged on macOS 26.7.3 (x86_64).
// Link with -framework OSAKit -framework Carbon.
#import <OSAKit/OSAKit.h>
#import <Carbon/Carbon.h>
#include <stdio.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		NSDictionary* error = nil;
		OSAScript* script = [[[OSAScript alloc] initWithSource:@"on greet(a)\nreturn a\nend greet\n6 * 7"] autorelease];
		CHECK(!script.isCompiled);
		CHECK([script compileAndReturnError:&error] && script.isCompiled);
		NSAppleEventDescriptor* result = [script executeAndReturnError:&error];
		CHECK(result.int32Value == 42 && error == nil);

		NSAppleEventDescriptor* target = [NSAppleEventDescriptor descriptorWithProcessIdentifier:getpid()];
		NSAppleEventDescriptor* event = [NSAppleEventDescriptor appleEventWithEventClass:'ascr' eventID:'psbr' targetDescriptor:target
			returnID:kAutoGenerateReturnID transactionID:kAnyTransactionID];
		[event setParamDescriptor:[NSAppleEventDescriptor descriptorWithString:@"greet"] forKeyword:'snam'];
		NSAppleEventDescriptor* list = [NSAppleEventDescriptor listDescriptor];
		[list insertDescriptor:[NSAppleEventDescriptor descriptorWithString:@"hello"] atIndex:0];
		[event setParamDescriptor:list forKeyword:keyDirectObject];
		result = [script executeAppleEvent:event error:&error];
		CHECK([result.stringValue isEqualToString:@"hello"]);

		// stored data loads again
		NSData* data = [script compiledDataForType:OSAStorageScriptType usingStorageOptions:OSANull error:&error];
		CHECK(data.length > 0);
		NSString* path = [NSTemporaryDirectory() stringByAppendingPathComponent:@"osakit_script_run.scpt"];
		CHECK([data writeToFile:path atomically:NO]);
		OSAScript* loaded = [[[OSAScript alloc] initWithContentsOfURL:[NSURL fileURLWithPath:path] error:&error] autorelease];
		CHECK(loaded != nil && loaded.isCompiled);
		CHECK([loaded.source rangeOfString:@"greet"].location != NSNotFound);
		CHECK([loaded executeAndReturnError:&error].int32Value == 42);
		[[NSFileManager defaultManager] removeItemAtPath:path error:NULL];

		OSAScript* failing = [[[OSAScript alloc] initWithSource:@"error \"boom\" number 42"] autorelease];
		error = nil;
		CHECK([failing executeAndReturnError:&error] == nil);
		CHECK([error[OSAScriptErrorNumberKey] intValue] == 42);
		CHECK([error[OSAScriptErrorMessageKey] isEqualToString:@"boom"]);
		CHECK([error[OSAScriptErrorRangeKey] rangeValue].location == 6);
	}
	printf("%s\n", failures ? "FAILED" : "ALL PASSED");
	return failures != 0;
}
