// The OSA calls (OpenScripting) on the AppleScript component through the Component Manager: compiling, running and displaying
// scripts, script errors and their source ranges, contexts, properties, storing and loading, and the component requests a client can
// ask about. Optional argument: a compiled script (.scpt) to load and run, whose displayed result is printed.
#include <CoreServices/CoreServices.h>
#include <OpenScripting/OpenScripting.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL: %s\n", #cond); failures++; } else printf("PASS: %s\n", #cond); } while (0)

static ComponentInstance as;

static void text(AEDesc* desc, const char* s)
{
	AECreateDesc(typeUTF8Text, s, strlen(s), desc);
}

// The UTF-8 text of a descriptor in a static buffer
static const char* str(const AEDesc* desc)
{
	static char buf[1024];
	AEDesc utf8;
	buf[0] = '\0';
	if (AECoerceDesc(desc, typeUTF8Text, &utf8) != noErr)
		return "<not text>";
	Size n = AEGetDescDataSize(&utf8);
	if (n >= (Size) sizeof(buf))
		n = sizeof(buf) - 1;
	AEGetDescData(&utf8, buf, n);
	buf[n] = '\0';
	AEDisposeDesc(&utf8);
	return buf;
}

// Compiles and runs source, and gives the displayed result (human-readable or source form)
static const char* run(const char* source, OSAID context, SInt32 displayMode, OSAError* errOut)
{
	static char result[1024];
	AEDesc src, shown;
	OSAID value = kOSANullScript;
	text(&src, source);
	OSAError err = OSACompileExecute(as, &src, context, kOSAModeNull, &value);
	AEDisposeDesc(&src);
	if (errOut)
		*errOut = err;
	if (err != noErr)
		return NULL;
	if (value == kOSANullScript)
		return "";
	if (OSADisplay(as, value, typeUTF8Text, displayMode, &shown) != noErr)
		return NULL;
	snprintf(result, sizeof(result), "%s", str(&shown));
	AEDisposeDesc(&shown);
	OSADispose(as, value);
	return result;
}

static Boolean equal(const char* got, const char* want)
{
	if (got == NULL || strcmp(got, want) != 0) {
		printf("  got \"%s\", expected \"%s\"\n", got ? got : "(error)", want);
		return false;
	}
	return true;
}

static void test_component(void)
{
	CHECK(CallComponentCanDo(as, kOSASelectCompile) == 1);
	CHECK(CallComponentCanDo(as, kOSASelectDoScript) == 1);
	CHECK(CallComponentCanDo(as, kOSASelectStartRecording) == 0);

	AEDesc name;
	CHECK(OSAScriptingComponentName(as, &name) == noErr);
	CHECK(equal(str(&name), "AppleScript"));
	AEDisposeDesc(&name);
}

static void test_compile_execute_display(void)
{
	CHECK(equal(run("1 + 2", kOSANullScript, kOSAModeDisplayForHumans, NULL), "3"));
	CHECK(equal(run("\"a\" & \"b\"", kOSANullScript, kOSAModeDisplayForHumans, NULL), "ab"));
	CHECK(equal(run("\"a\" & \"b\"", kOSANullScript, kOSAModeNull, NULL), "\"ab\""));
	CHECK(equal(run("{1, \"x\", {a:true}}", kOSANullScript, kOSAModeNull, NULL), "{1, \"x\", {a:true}}"));
	CHECK(equal(run("set x to 5", kOSANullScript, kOSAModeNull, NULL), "5"));

	// the source of a compiled script
	AEDesc src, source;
	OSAID script = kOSANullScript;
	text(&src, "return 1 + 1");
	CHECK(OSACompile(as, &src, kOSAModeNull, &script) == noErr);
	CHECK(OSAGetSource(as, script, typeUTF8Text, &source) == noErr);
	CHECK(equal(str(&source), "return 1 + 1"));
	AEDisposeDesc(&source);
	CFAttributedStringRef attributed = NULL;
	CHECK(OSACopySourceString(as, script, kOSAModeNull, &attributed) == noErr && attributed != NULL);
	if (attributed) {
		char buf[64];
		CFStringGetCString(CFAttributedStringGetString(attributed), buf, sizeof(buf), kCFStringEncodingUTF8);
		CHECK(equal(buf, "return 1 + 1"));
		CFRelease(attributed);
	}
	OSADispose(as, script);
	AEDisposeDesc(&src);

	// OSADoScript gives the result as text
	AEDesc result;
	text(&src, "2 * 21");
	CHECK(OSADoScript(as, &src, kOSANullScript, typeUTF8Text, kOSAModeNull, &result) == noErr);
	CHECK(equal(str(&result), "42"));
	AEDisposeDesc(&result);
	AEDisposeDesc(&src);
}

static void error_range(SInt32* start, SInt32* end)
{
	AEDesc range, record;
	DescType type;
	Size size;
	*start = *end = -1;
	if (OSAScriptError(as, kOSAErrorRange, typeOSAErrorRange, &range) != noErr)
		return;
	if (AECoerceDesc(&range, typeAERecord, &record) == noErr) {
		AEGetParamPtr(&record, keyOSASourceStart, typeSInt32, &type, start, sizeof(*start), &size);
		AEGetParamPtr(&record, keyOSASourceEnd, typeSInt32, &type, end, sizeof(*end), &size);
		AEDisposeDesc(&record);
	}
	AEDisposeDesc(&range);
}

static void test_errors(void)
{
	OSAError err;
	AEDesc desc;
	SInt32 number = 0, start, end;

	// a syntax error
	CHECK(run("set x to (1 +", kOSANullScript, kOSAModeNull, &err) == NULL);
	CHECK(err == errOSAScriptError);
	CHECK(OSAScriptError(as, kOSAErrorNumber, typeSInt32, &desc) == noErr);
	AEGetDescData(&desc, &number, sizeof(number));
	AEDisposeDesc(&desc);
	CHECK(number == -2741);

	// a run-time error with its message and range
	CHECK(run("set y to 1\nerror \"bad\" number 42", kOSANullScript, kOSAModeNull, &err) == NULL);
	CHECK(err == errOSAScriptError);
	CHECK(OSAScriptError(as, kOSAErrorNumber, typeSInt32, &desc) == noErr);
	AEGetDescData(&desc, &number, sizeof(number));
	AEDisposeDesc(&desc);
	CHECK(number == 42);
	CHECK(OSAScriptError(as, kOSAErrorMessage, typeUTF8Text, &desc) == noErr);
	CHECK(equal(str(&desc), "bad"));
	AEDisposeDesc(&desc);
	error_range(&start, &end);
	// within the error statement on the second line
	CHECK(start >= 11 && end <= 33 && start < end);
	printf("  range %d..%d\n", (int) start, (int) end);
}

static void test_context_and_properties(void)
{
	OSAID context = kOSANullScript;
	AEDesc name, value;
	text(&name, "ctx");
	CHECK(OSAMakeContext(as, &name, kOSANullScript, &context) == noErr);
	AEDisposeDesc(&name);

	// globals set in a context stay there for the next script
	CHECK(equal(run("global g\nset g to 10", context, kOSAModeNull, NULL), "10"));
	CHECK(equal(run("global g\ng + 1", context, kOSAModeNull, NULL), "11"));

	// properties of a compiled script
	AEDesc src;
	OSAID script = kOSANullScript, prop = kOSANullScript;
	text(&src, "property p : 7\nreturn p");
	CHECK(OSACompile(as, &src, kOSAModeNull, &script) == noErr);
	AEDisposeDesc(&src);
	text(&name, "p");
	CHECK(OSAGetProperty(as, kOSAModeNull, script, &name, &prop) == noErr);
	CHECK(OSADisplay(as, prop, typeUTF8Text, kOSAModeNull, &value) == noErr);
	CHECK(equal(str(&value), "7"));
	AEDisposeDesc(&value);
	OSADispose(as, prop);

	SInt32 eight = 8;
	AEDesc number;
	AECreateDesc(typeSInt32, &eight, sizeof(eight), &number);
	CHECK(OSACoerceFromDesc(as, &number, kOSAModeNull, &prop) == noErr);
	AEDisposeDesc(&number);
	CHECK(OSASetProperty(as, kOSAModeNull, script, &name, prop) == noErr);
	OSADispose(as, prop);
	AEDisposeDesc(&name);

	OSAID result = kOSANullScript;
	CHECK(OSAExecute(as, script, kOSANullScript, kOSAModeNull, &result) == noErr);
	CHECK(OSADisplay(as, result, typeUTF8Text, kOSAModeNull, &value) == noErr);
	CHECK(equal(str(&value), "8"));
	AEDisposeDesc(&value);
	OSADispose(as, result);

	AEDescList names;
	long count = 0;
	CHECK(OSAGetPropertyNames(as, kOSAModeNull, script, &names) == noErr);
	AECountItems(&names, &count);
	CHECK(count >= 1);
	AEDisposeDesc(&names);

	// store and load keep the property value
	AEDesc stored;
	OSAID loaded = kOSANullScript;
	CHECK(OSAStore(as, script, typeOSAGenericStorage, kOSAModeNull, &stored) == noErr);
	DescType storage = 0;
	CHECK(OSAGetStorageType(stored.dataHandle, &storage) == noErr && storage == kAppleScriptSubtype);
	CHECK(OSALoad(as, &stored, kOSAModeNull, &loaded) == noErr);
	AEDisposeDesc(&stored);
	CHECK(OSAExecute(as, loaded, kOSANullScript, kOSAModeNull, &result) == noErr);
	CHECK(OSADisplay(as, result, typeUTF8Text, kOSAModeNull, &value) == noErr);
	CHECK(equal(str(&value), "8"));
	AEDisposeDesc(&value);
	OSADispose(as, result);
	OSADispose(as, loaded);
	OSADispose(as, script);
	OSADispose(as, context);

	CHECK(OSADispose(as, 0x7fffff00) == errOSAInvalidID);
}

static void run_file(const char* path)
{
	FSRef ref;
	OSAID script = kOSANullScript, result = kOSANullScript;
	CHECK(FSPathMakeRef((const UInt8*) path, &ref, NULL) == noErr);
	Boolean storable = false;
	CHECK(OSALoadFile(as, &ref, &storable, kOSAModeNull, &script) == noErr);
	OSAError err = OSAExecute(as, script, kOSANullScript, kOSAModeNull, &result);
	if (err == noErr && result != kOSANullScript) {
		AEDesc value;
		if (OSADisplay(as, result, typeUTF8Text, kOSAModeNull, &value) == noErr) {
			printf("RESULT: %s\n", str(&value));
			AEDisposeDesc(&value);
		}
		OSADispose(as, result);
	} else {
		printf("RESULT: error %d\n", (int) err);
	}
	OSADispose(as, script);
}

int main(int argc, char** argv)
{
	as = OpenDefaultComponent(kOSAComponentType, kAppleScriptSubtype);
	CHECK(as != NULL);
	if (as == NULL) {
		printf("FAILED\n");
		return 1;
	}
	test_component();
	test_compile_execute_display();
	test_errors();
	test_context_and_properties();
	if (argc > 1)
		run_file(argv[1]);
	CHECK(CloseComponent(as) == noErr);
	printf("%s\n", failures ? "FAILED" : "ALL PASSED");
	return failures != 0;
}
