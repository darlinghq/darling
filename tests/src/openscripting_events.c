// Apple events sent to AppleScript script contexts with OSAExecuteEvent and OSADoEvent, the difference between a compiled
// script and a script context, OSACopyID and the script information of OSAGetScriptInfo and OSASetScriptInfo. The program
// passes unchanged on macOS 26.7.3 (x86_64).
// Link with -framework Carbon.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static ComponentInstance as;

// The source form of a script value, "" for none
static const char* shown(OSAID id)
{
	static char buf[4][512];
	static int slot;
	slot = (slot + 1) & 3;
	buf[slot][0] = '\0';
	AEDesc d = { typeNull, NULL };
	if (id != kOSANullScript && OSADisplay(as, id, typeUTF8Text, kOSAModeNull, &d) == noErr) {
		Size n = AEGetDescDataSize(&d);
		if (n > 511)
			n = 511;
		AEGetDescData(&d, buf[slot], n);
		buf[slot][n] = '\0';
		AEDisposeDesc(&d);
	}
	return buf[slot];
}

static OSAID compile(const char* source, SInt32 mode)
{
	AEDesc d;
	AECreateDesc(typeUTF8Text, source, strlen(source), &d);
	OSAID id = kOSANullScript;
	OSAError err = OSACompile(as, &d, mode, &id);
	AEDisposeDesc(&d);
	if (err != noErr)
		printf("compile error %d: %s\n", (int) err, source);
	return id;
}

static AppleEvent event(AEEventClass eventClass, AEEventID eventID)
{
	AEAddressDesc target;
	pid_t self = getpid();
	AECreateDesc(typeKernelProcessID, &self, sizeof(self), &target);
	AppleEvent ev;
	AECreateAppleEvent(eventClass, eventID, &target, kAutoGenerateReturnID, kAnyTransactionID, &ev);
	AEDisposeDesc(&target);
	return ev;
}

static void put_text(AppleEvent* ev, AEKeyword key, const char* text)
{
	AEPutParamPtr(ev, key, typeUTF8Text, text, strlen(text));
}

static void put_list(AppleEvent* ev, AEKeyword key, int count, const char* const* items)
{
	AEDescList list;
	AECreateList(NULL, 0, false, &list);
	for (int i = 0; i < count; i++)
		AEPutPtr(&list, 0, typeUTF8Text, items[i], strlen(items[i]));
	AEPutParamDesc(ev, key, &list);
	AEDisposeDesc(&list);
}

static AppleEvent subroutine(const char* name)
{
	AppleEvent ev = event('ascr', 'psbr');
	put_text(&ev, 'snam', name);
	return ev;
}

// The result of an event sent to a context, in source form
static const char* send(AppleEvent* ev, OSAID context, OSAError* err)
{
	OSAID result = kOSANullScript;
	*err = OSAExecuteEvent(as, ev, context, kOSAModeNull, &result);
	const char* text = shown(result);
	if (result != kOSANullScript)
		OSADispose(as, result);
	AEDisposeDesc(ev);
	return text;
}

static SInt32 error_number(void)
{
	SInt32 n = 0;
	AEDesc d = { typeNull, NULL };
	if (OSAScriptError(as, kOSAErrorNumber, typeSInt32, &d) == noErr) {
		AEGetDescData(&d, &n, sizeof(n));
		AEDisposeDesc(&d);
	}
	return n;
}

#define SENDS(ev_, ctx, wantErr, want) do { \
	AppleEvent e_ = (ev_); OSAError err_; const char* got_ = send(&e_, ctx, &err_); \
	if (err_ != (wantErr) || strcmp(got_, want) != 0) { \
		printf("FAIL %d: error %d result %s\n", __LINE__, (int) err_, got_); failures++; } \
} while (0)

static const char* const kScript =
	"property count_ : 0\n"
	"on run argv\n return {\"run\", argv}\nend run\n"
	"on greet(a, b)\n return a & b\nend greet\n"
	"on bare()\n return \"bare\"\nend bare\n"
	"on nothing()\nend nothing\n"
	"on bump()\n set count_ to count_ + 1\n return count_\nend bump\n"
	"on fail()\n error \"boom\" number 42\nend fail\n"
	"on open x\n return {\"open\", x}\nend open\n"
	"on idle\n return 7\nend idle\n"
	"on quit\n return \"quit\"\nend quit\n"
	"on reopen\n return \"reopen\"\nend reopen\n"
	"on add to x given extra:e\n return x & e\nend add\n";

static void test_events(void)
{
	OSAID script = compile(kScript, kOSAModeCompileIntoContext);
	const char* ab[] = { "A", "B" };
	AppleEvent ev;

	ev = event(kCoreEventClass, kAEOpenApplication);
	put_list(&ev, keyDirectObject, 2, ab);
	SENDS(ev, script, noErr, "{\"run\", {\"A\", \"B\"}}");
	ev = event(kCoreEventClass, kAEOpenApplication);
	SENDS(ev, script, noErr, "{\"run\", current application}");

	ev = subroutine("greet");
	put_list(&ev, keyDirectObject, 2, ab);
	SENDS(ev, script, noErr, "\"AB\"");
	ev = subroutine("GREET");
	put_list(&ev, keyDirectObject, 2, ab);
	SENDS(ev, script, noErr, "\"AB\"");
	SENDS(subroutine("bare"), script, noErr, "\"bare\"");
	SENDS(subroutine("nothing"), script, noErr, "");
	SENDS(subroutine("bump"), script, noErr, "1");
	SENDS(subroutine("bump"), script, noErr, "2");
	SENDS(subroutine("missing"), script, errAEEventNotHandled, "");
	SENDS(event('ascr', 'psbr'), script, errAEDescNotFound, "");

	ev = subroutine("greet");
	put_list(&ev, keyDirectObject, 1, ab);
	SENDS(ev, script, errOSAScriptError, "");
	CHECK(error_number() == -1721);
	SENDS(subroutine("fail"), script, errOSAScriptError, "");
	CHECK(error_number() == 42);

	// a labeled handler: a preposition keyword and the list of user labels
	ev = subroutine("add");
	put_text(&ev, 'to  ', "x");
	const char* given[] = { "extra", "E" };
	put_list(&ev, 'usrf', 2, given);
	SENDS(ev, script, noErr, "\"xE\"");
	ev = subroutine("add");
	put_text(&ev, 'to  ', "x");
	SENDS(ev, script, errOSAScriptError, "");
	CHECK(error_number() == -1701);

	ev = event(kCoreEventClass, kAEOpenDocuments);
	put_list(&ev, keyDirectObject, 2, ab);
	SENDS(ev, script, noErr, "{\"open\", {\"A\", \"B\"}}");
	SENDS(event(kCoreEventClass, kAEQuitApplication), script, noErr, "\"quit\"");
	SENDS(event(kCoreEventClass, kAEReopenApplication), script, noErr, "\"reopen\"");
	SENDS(event('misc', 'idle'), script, noErr, "7");
	SENDS(event('samp', 'foob'), script, errAEEventNotHandled, "");
	SENDS(event(kCoreEventClass, kAEPrintDocuments), script, errAEEventNotHandled, "");
	OSADispose(as, script);

	// a handler of an event written with its codes
	OSAID codes = compile("on \xc2\xab" "event sampfoob\xc2\xbb x given \xc2\xab" "class abcd\xc2\xbb:y\n return {x, y}\nend\n",
		kOSAModeCompileIntoContext);
	ev = event('samp', 'foob');
	put_text(&ev, keyDirectObject, "D");
	put_text(&ev, 'abcd', "Y");
	SENDS(ev, codes, noErr, "{\"D\", \"Y\"}");
	OSADispose(as, codes);

	// the top-level statements of a script without a run handler are its run handler
	OSAID top = compile("property n : 0\nset n to n + 10\n{\"top\", n}", kOSAModeCompileIntoContext);
	SENDS(event(kCoreEventClass, kAEOpenApplication), top, noErr, "{\"top\", 10}");
	SENDS(event(kCoreEventClass, kAEOpenApplication), top, noErr, "{\"top\", 20}");
	OSADispose(as, top);

	// a context made with OSAMakeContext, with a handler compiled into it
	OSAID context = kOSANullScript;
	CHECK(OSAMakeContext(as, NULL, kOSANullScript, &context) == noErr);
	AEDesc d;
	const char* hi = "on hi()\n return \"hi\"\nend hi\n";
	AECreateDesc(typeUTF8Text, hi, strlen(hi), &d);
	CHECK(OSACompile(as, &d, kOSAModeCompileIntoContext | kOSAModeAugmentContext, &context) == noErr);
	AEDisposeDesc(&d);
	SENDS(subroutine("hi"), context, noErr, "\"hi\"");
	OSADispose(as, context);
}

// A compiled script that is not a context has no handlers for events, and executing it runs its statements only
static void test_compiled_script(void)
{
	OSAID plain = compile("on run\n return 1\nend run\n", kOSAModeNull);
	OSAID context = compile("on run\n return 1\nend run\n", kOSAModeCompileIntoContext);
	OSAID result = kOSANullScript;

	CHECK(OSAExecute(as, plain, kOSANullScript, kOSAModeNull, &result) == noErr);
	CHECK(strcmp(shown(result), "\xc2\xab" "handler run\xc2\xbb") == 0);
	result = kOSANullScript;
	CHECK(OSAExecute(as, context, kOSANullScript, kOSAModeNull, &result) == noErr);
	CHECK(strcmp(shown(result), "1") == 0);
	SENDS(event(kCoreEventClass, kAEOpenApplication), plain, noErr, "");
	SENDS(subroutine("run"), plain, errAEEventNotHandled, "");
	SENDS(event(kCoreEventClass, kAEOpenApplication), kOSANullScript, noErr, "");

	// storing keeps what kind of script it is
	for (int i = 0; i < 2; i++) {
		AEDesc stored = { typeNull, NULL };
		OSAID loaded = kOSANullScript;
		long isContext = -1;
		CHECK(OSAStore(as, i ? context : plain, typeOSAGenericStorage, kOSAModeNull, &stored) == noErr);
		CHECK(OSALoad(as, &stored, kOSAModeNull, &loaded) == noErr);
		CHECK(OSAGetScriptInfo(as, loaded, kOSAScriptIsTypeScriptContext, &isContext) == noErr && isContext == i);
		AEDisposeDesc(&stored);
		OSADispose(as, loaded);
	}
	OSADispose(as, plain);
	OSADispose(as, context);
}

static void check_reply(const char* source, const char* handler, OSAError wantErr, SInt32 wantNumber, const char* wantMessage,
	SInt32 wantResult)
{
	OSAID script = compile(source, kOSAModeCompileIntoContext);
	AppleEvent ev = subroutine(handler);
	AppleEvent reply = { typeNull, NULL };
	CHECK(OSADoEvent(as, &ev, script, kOSAModeNull, &reply) == wantErr);
	CHECK(reply.descriptorType != typeNull);
	DescType type;
	Size size;
	SInt32 n = 0;
	if (wantNumber != 0) {
		char message[64] = "";
		CHECK(AEGetParamPtr(&reply, keyErrorNumber, typeSInt32, &type, &n, sizeof(n), &size) == noErr && n == wantNumber);
		CHECK(AEGetParamPtr(&reply, keyErrorString, typeUTF8Text, &type, message, sizeof(message) - 1, &size) == noErr
			&& strcmp(message, wantMessage) == 0);
	} else if (wantErr == noErr) {
		CHECK(AEGetParamPtr(&reply, keyDirectObject, typeSInt32, &type, &n, sizeof(n), &size) == noErr && n == wantResult);
	}
	AEDisposeDesc(&reply);
	AEDisposeDesc(&ev);
	OSADispose(as, script);
}

static long info(OSAID id, OSType selector)
{
	long value = -99;
	OSAError err = OSAGetScriptInfo(as, id, selector, &value);
	return err != noErr ? err : value;
}

static void test_copy_and_info(void)
{
	OSAID script = compile("property n : 0\non bump()\n set n to n + 1\n return n\nend bump\n", kOSAModeCompileIntoContext);
	SENDS(subroutine("bump"), script, noErr, "1");

	OSAID copy = kOSANullScript;
	CHECK(OSACopyID(as, script, &copy) == noErr && copy != kOSANullScript && copy != script);
	// the copy and the original are the same script
	SENDS(subroutine("bump"), copy, noErr, "2");
	SENDS(subroutine("bump"), script, noErr, "3");
	OSAID other = compile("return 5", kOSAModeNull);
	OSAID same = other;
	CHECK(OSACopyID(as, script, &same) == noErr && same == other);
	SENDS(subroutine("bump"), same, noErr, "4");
	OSAID bad = 9999;
	CHECK(OSACopyID(as, script, &bad) == errOSAInvalidID && bad == 9999);
	CHECK(OSACopyID(as, 9999, &copy) == errOSAInvalidID);
	CHECK(OSACopyID(as, kOSANullScript, &copy) == errOSAInvalidID);

	OSAID plain = compile("return 1", kOSAModeNull);
	OSAID context = kOSANullScript;
	OSAMakeContext(as, NULL, kOSANullScript, &context);
	CHECK(info(plain, kOSAScriptIsTypeCompiledScript) == 1);
	CHECK(info(plain, kOSAScriptIsTypeScriptContext) == 0);
	CHECK(info(plain, kOSAScriptIsTypeScriptValue) == 1);
	CHECK(info(plain, kOSACanGetSource) == 1);
	CHECK(info(plain, kOSAScriptBestType) == typeScript);
	CHECK(info(context, kOSAScriptIsTypeCompiledScript) == 0);
	CHECK(info(context, kOSAScriptIsTypeScriptContext) == 1);
	CHECK(info(context, kOSACanGetSource) == 0);
	CHECK(info(script, kOSAScriptIsModified) == 1);
	CHECK(info(plain, kOSAScriptIsModified) == 0);
	CHECK(OSASetScriptInfo(as, plain, kOSAScriptIsModified, 1) == noErr && info(plain, kOSAScriptIsModified) == 0);
	CHECK(OSASetScriptInfo(as, context, kOSAScriptIsModified, 1) == noErr && info(context, kOSAScriptIsModified) == 0);
	CHECK(OSASetScriptInfo(as, script, kOSAScriptIsModified, 0) == noErr && info(script, kOSAScriptIsModified) == 1);
	CHECK(OSASetScriptInfo(as, plain, kOSACanGetSource, 0) == errOSABadSelector);
	CHECK(info(plain, 'zzzz') == errOSABadSelector);
	CHECK(info(9999, kOSACanGetSource) == errOSAInvalidID);
	CHECK(info(kOSANullScript, kOSACanGetSource) == errOSAInvalidID);

	OSAID five = kOSANullScript;
	OSAExecute(as, other, kOSANullScript, kOSAModeNull, &five);
	OSADispose(as, script);
	OSADispose(as, copy);
	OSADispose(as, other);
	OSADispose(as, plain);
	OSADispose(as, context);
}

int main(void)
{
	as = OpenDefaultComponent(kOSAComponentType, kAppleScriptSubtype);
	CHECK(as != NULL);
	if (as == NULL)
		return 1;
	test_events();
	test_compiled_script();
	check_reply("on f()\n return 3\nend f\n", "f", noErr, 0, NULL, 3);
	check_reply("on f()\n error \"boom\" number 42\nend f\n", "f", errOSAScriptError, 42, "boom", 0);
	check_reply("on f()\n return 3\nend f\n", "g", errAEEventNotHandled, 0, NULL, 0);
	test_copy_and_info();
	CloseComponent(as);
	printf("%s\n", failures ? "FAILED" : "ALL PASSED");
	return failures != 0;
}
