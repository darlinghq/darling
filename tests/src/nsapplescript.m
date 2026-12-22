// NSAppleScript: compiling, running scripts and their handlers, results as descriptors, the error dictionary, and loading
// scripts from files. The program passes unchanged on macOS 26.7.3 (x86_64). Argument: a directory for temporary files.
// Link with -framework Foundation -framework Carbon.
#import <Foundation/Foundation.h>
#import <Carbon/Carbon.h>
#include <stdio.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static NSAppleScript* scriptOf(NSString* source)
{
	return [[[NSAppleScript alloc] initWithSource:source] autorelease];
}

static NSAppleEventDescriptor* run(NSString* source, NSDictionary** error)
{
	*error = nil;
	return [scriptOf(source) executeAndReturnError:error];
}

static int number(NSDictionary* error)
{
	return [error[NSAppleScriptErrorNumber] intValue];
}

static NSRange range(NSDictionary* error)
{
	return [error[NSAppleScriptErrorRange] rangeValue];
}

static NSAppleEventDescriptor* subroutine(NSString* name, NSArray* arguments)
{
	NSAppleEventDescriptor* target = [NSAppleEventDescriptor descriptorWithProcessIdentifier:getpid()];
	NSAppleEventDescriptor* event = [NSAppleEventDescriptor appleEventWithEventClass:'ascr' eventID:'psbr' targetDescriptor:target
		returnID:kAutoGenerateReturnID transactionID:kAnyTransactionID];
	[event setParamDescriptor:[NSAppleEventDescriptor descriptorWithString:name] forKeyword:'snam'];
	NSAppleEventDescriptor* list = [NSAppleEventDescriptor listDescriptor];
	for (NSString* argument in arguments)
		[list insertDescriptor:[NSAppleEventDescriptor descriptorWithString:argument] atIndex:0];
	[event setParamDescriptor:list forKeyword:keyDirectObject];
	return event;
}

static void testResults(void)
{
	NSDictionary* error;
	NSAppleEventDescriptor* r = run(@"return 1 + 2", &error);
	CHECK(error == nil && r.descriptorType == typeSInt32 && r.int32Value == 3);
	r = run(@"return \"a\" & \"b\"", &error);
	CHECK(r.descriptorType == typeUnicodeText && [r.stringValue isEqualToString:@"ab"]);
	r = run(@"{1, {\"x\"}}", &error);
	CHECK(r.descriptorType == typeAEList && r.numberOfItems == 2);
	CHECK([[[[r descriptorAtIndex:2] descriptorAtIndex:1] stringValue] isEqualToString:@"x"]);
	r = run(@"2.5", &error);
	CHECK(r.descriptorType == typeIEEE64BitFloatingPoint);
	r = run(@"class of 1", &error);
	CHECK(r.descriptorType == typeType && r.typeCodeValue == 'long');
	// no value is a null descriptor, not nil
	r = run(@"", &error);
	CHECK(r != nil && r.descriptorType == typeNull && error == nil);
	r = run(@"on foo()\nend foo", &error);
	CHECK(r != nil && r.descriptorType == typeNull);
	r = run(@"on run\nreturn 1\nend run", &error);
	CHECK(r.int32Value == 1);
	// a run handler with a parameter gets the script
	r = run(@"on run argv\nreturn {class of argv, argv}\nend run", &error);
	CHECK(r.numberOfItems == 2 && [[r descriptorAtIndex:2] descriptorType] == typeScript);
}

static void testErrors(void)
{
	NSDictionary* error = nil;
	NSAppleScript* script = scriptOf(@"set x to");
	CHECK(!script.isCompiled);
	CHECK(![script compileAndReturnError:&error]);
	CHECK(!script.isCompiled);
	CHECK(number(error) == -2741);
	CHECK([error[NSAppleScriptErrorMessage] isEqualToString:@"Expected expression but found end of script."]);
	CHECK([error[NSAppleScriptErrorBriefMessage] isEqualToString:error[NSAppleScriptErrorMessage]]);
	CHECK(range(error).location == 8 && range(error).length == 0);
	CHECK(error[NSAppleScriptErrorAppName] == nil);
	CHECK(run(@"set x to", &error) == nil && number(error) == -2741);

	script = scriptOf(@"error \"boom\" number 42");
	error = nil;
	CHECK([script executeAndReturnError:&error] == nil);
	CHECK(script.isCompiled);
	CHECK(number(error) == 42 && [error[NSAppleScriptErrorMessage] isEqualToString:@"boom"]);
	CHECK(range(error).location == 6 && range(error).length == 6);
	CHECK([error[NSAppleScriptErrorAppName] isEqualToString:[[NSProcessInfo processInfo] processName]]);

	CHECK(run(@"set x to 1\ny + x", &error) == nil);
	CHECK(number(error) == -2753 && range(error).location == 11 && range(error).length == 1);
	CHECK(error[NSAppleScriptErrorAppName] == nil);
	CHECK(run(@"error number -128", &error) == nil);
	CHECK(number(error) == -128 && [error[NSAppleScriptErrorMessage] isEqualToString:@"User canceled."]);
}

static void testHandlers(void)
{
	NSDictionary* error = nil;
	NSAppleScript* script = scriptOf(@"property n : 0\non greet(a)\nset n to n + 1\nreturn {a, n}\nend greet\n"
		"on fail()\nerror \"f\" number 3\nend fail\nset n to n + 10\nn");
	CHECK([script compileAndReturnError:&error] && error == nil && script.isCompiled);
	NSAppleEventDescriptor* r = [script executeAppleEvent:subroutine(@"greet", @[@"q"]) error:&error];
	CHECK([[[r descriptorAtIndex:1] stringValue] isEqualToString:@"q"] && [[r descriptorAtIndex:2] int32Value] == 1);
	r = [script executeAppleEvent:subroutine(@"GreeT", @[@"q"]) error:&error];
	CHECK([[r descriptorAtIndex:2] int32Value] == 2);
	CHECK([script executeAppleEvent:subroutine(@"fail", @[]) error:&error] == nil && number(error) == 3);
	error = nil;
	CHECK([script executeAppleEvent:subroutine(@"nohandler", @[]) error:&error] == nil && number(error) == errAEEventNotHandled);
	CHECK(error[NSAppleScriptErrorMessage] == nil);
	CHECK([[script executeAndReturnError:&error] int32Value] == 12);

	// a copy is uncompiled and starts again
	NSAppleScript* copy = [[script copy] autorelease];
	CHECK(copy != script && !copy.isCompiled && [copy.source isEqualToString:script.source]);
	r = [copy executeAppleEvent:subroutine(@"greet", @[@"c"]) error:&error];
	CHECK(copy.isCompiled && [[r descriptorAtIndex:2] int32Value] == 1);

	// an event compiles the script first
	script = scriptOf(@"on greet(a)\nreturn a\nend greet");
	r = [script executeAppleEvent:subroutine(@"greet", @[@"z"]) error:&error];
	CHECK(script.isCompiled && [r.stringValue isEqualToString:@"z"]);
}

static void testFiles(NSString* directory)
{
	NSDictionary* error = nil;
	NSString* text = [directory stringByAppendingPathComponent:@"text.applescript"];
	[@"return \"from file\"\n" writeToFile:text atomically:NO encoding:NSUTF8StringEncoding error:NULL];
	NSAppleScript* script = [[[NSAppleScript alloc] initWithContentsOfURL:[NSURL fileURLWithPath:text] error:&error] autorelease];
	CHECK(script != nil && error == nil && script.isCompiled);
	CHECK([script.source hasPrefix:@"return \"from file\""]);
	CHECK([[[script executeAndReturnError:&error] stringValue] isEqualToString:@"from file"]);

	// a compiled script
	NSString* compiled = [directory stringByAppendingPathComponent:@"compiled.scpt"];
	ComponentInstance component = OpenDefaultComponent(kOSAComponentType, kAppleScriptSubtype);
	const char* source = "on greet(a)\n return a\nend greet\n\"ran\"";
	AEDesc input, stored = { typeNull, NULL };
	AECreateDesc(typeUTF8Text, source, strlen(source), &input);
	OSAID id = kOSANullScript;
	CHECK(OSACompile(component, &input, kOSAModeCompileIntoContext, &id) == noErr);
	CHECK(OSAStore(component, id, typeOSAGenericStorage, kOSAModeNull, &stored) == noErr);
	NSAppleEventDescriptor* storedDescriptor = [[[NSAppleEventDescriptor alloc] initWithAEDescNoCopy:&stored] autorelease];
	[storedDescriptor.data writeToFile:compiled atomically:NO];
	AEDisposeDesc(&input);
	CloseComponent(component);

	error = nil;
	script = [[[NSAppleScript alloc] initWithContentsOfURL:[NSURL fileURLWithPath:compiled] error:&error] autorelease];
	CHECK(script != nil && script.isCompiled);
	CHECK([script.source rangeOfString:@"greet"].location != NSNotFound);
	CHECK([[[script executeAndReturnError:&error] stringValue] isEqualToString:@"ran"]);
	NSAppleEventDescriptor* r = [script executeAppleEvent:subroutine(@"greet", @[@"g"]) error:&error];
	CHECK([r.stringValue isEqualToString:@"g"]);

	error = nil;
	script = [[NSAppleScript alloc] initWithContentsOfURL:[NSURL fileURLWithPath:[directory stringByAppendingPathComponent:@"missing"]]
		error:&error];
	CHECK(script == nil && number(error) == fnfErr && error.count == 1);
	NSString* bad = [directory stringByAppendingPathComponent:@"bad.applescript"];
	[@"set x to" writeToFile:bad atomically:NO encoding:NSUTF8StringEncoding error:NULL];
	error = nil;
	script = [[NSAppleScript alloc] initWithContentsOfURL:[NSURL fileURLWithPath:bad] error:&error];
	CHECK(script == nil && number(error) == -2741);
}

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		testResults();
		testErrors();
		testHandlers();
		testFiles(argc > 1 ? [NSString stringWithUTF8String:argv[1]] : NSTemporaryDirectory());
	}
	printf("%s\n", failures ? "FAILED" : "ALL PASSED");
	return failures != 0;
}
