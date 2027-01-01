// The generic scripting component (kOSAGenericScriptingComponentSubtype): choosing components, the script IDs it hands out,
// and the OSA calls passed on to AppleScript. The program passes unchanged on macOS 26.7.3 (x86_64).
// Link with -framework Carbon.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static ComponentInstance generic;

static const char* shown(ComponentInstance ci, OSAID id)
{
	static char buf[256];
	buf[0] = '\0';
	AEDesc d = { typeNull, NULL };
	if (id != kOSANullScript && OSADisplay(ci, id, typeUTF8Text, kOSAModeNull, &d) == noErr) {
		Size n = AEGetDescDataSize(&d);
		if (n > 255)
			n = 255;
		AEGetDescData(&d, buf, n);
		buf[n] = '\0';
		AEDisposeDesc(&d);
	}
	return buf;
}

static OSAID compile(ComponentInstance ci, const char* source, OSAError* err)
{
	AEDesc d;
	AECreateDesc(typeUTF8Text, source, strlen(source), &d);
	OSAID id = kOSANullScript;
	*err = OSACompile(ci, &d, kOSAModeNull, &id);
	AEDisposeDesc(&d);
	return id;
}

int main(void)
{
	generic = OpenDefaultComponent(kOSAComponentType, kOSAGenericScriptingComponentSubtype);
	CHECK(generic != NULL);
	if (generic == NULL)
		return 1;
	OSAError err;

	ScriptingComponentSelector subtype = 0;
	CHECK(OSAGetDefaultScriptingComponent(generic, &subtype) == noErr && subtype == kAppleScriptSubtype);
	CHECK(OSASetDefaultScriptingComponent(generic, 'zzzz') == errOSACantOpenComponent);
	CHECK(OSASetDefaultScriptingComponent(generic, kAppleScriptSubtype) == noErr);

	// quirk: the generic component has a name of its own, not the default component's
	AEDesc name = { typeNull, NULL };
	char bytes[6];
	CHECK(OSAScriptingComponentName(generic, &name) == noErr && name.descriptorType == typeChar);
	CHECK(AEGetDescDataSize(&name) == 6 && AEGetDescData(&name, bytes, 6) == noErr && memcmp(bytes, "Applet", 6) == 0);
	AEDisposeDesc(&name);

	ComponentInstance apple = NULL, again = NULL, none = NULL;
	CHECK(OSAGetScriptingComponent(generic, kAppleScriptSubtype, &apple) == noErr && apple != NULL);
	CHECK(OSAGetScriptingComponent(generic, kAppleScriptSubtype, &again) == noErr && again == apple);
	CHECK(OSAGetScriptingComponent(generic, 'zzzz', &none) == errOSACantOpenComponent);

	OSAID script = compile(generic, "6 * 7", &err);
	CHECK(err == noErr && script != kOSANullScript);

	// the generic ID stays usable after translation
	OSAID real = script;
	ComponentInstance owner = NULL;
	CHECK(OSAGenericToRealID(generic, &real, &owner) == noErr && real != script && owner == apple);
	OSAID value = kOSANullScript;
	CHECK(OSAExecute(generic, script, kOSANullScript, kOSAModeNull, &value) == noErr);
	CHECK(strcmp(shown(generic, value), "42") == 0);
	value = kOSANullScript;
	CHECK(OSAExecute(owner, real, kOSANullScript, kOSAModeNull, &value) == noErr);
	CHECK(strcmp(shown(owner, value), "42") == 0);
	CHECK(OSAExecute(generic, real, kOSANullScript, kOSAModeNull, &value) == errOSAInvalidID);
	OSAID back = real;
	CHECK(OSARealToGenericID(generic, &back, owner) == noErr && back == script);
	OSAID own = compile(apple, "3", &err);
	OSAID wrapped = own;
	CHECK(OSARealToGenericID(generic, &wrapped, apple) == noErr && wrapped != own);
	long isCompiled = 0;
	CHECK(OSAGetScriptInfo(apple, own, kOSAScriptIsTypeCompiledScript, &isCompiled) == noErr && isCompiled == 1);

	OSAID bad = 9999;
	CHECK(OSAGenericToRealID(generic, &bad, &owner) == errOSAInvalidID);
	bad = kOSANullScript;
	CHECK(OSAGenericToRealID(generic, &bad, &owner) == errOSAInvalidID);
	CHECK(OSARealToGenericID(generic, &real, generic) == invalidComponentID);
	CHECK(OSAExecute(generic, 9999, kOSANullScript, kOSAModeNull, &value) == errOSAInvalidID);
	CHECK(OSADispose(generic, 9999) == errOSAInvalidID);
	CHECK(OSADispose(generic, kOSANullScript) == errOSAInvalidID);
	CHECK(OSADispose(generic, wrapped) == noErr);
	CHECK(OSAGetScriptInfo(apple, own, kOSAScriptIsTypeCompiledScript, &isCompiled) == errOSAInvalidID);

	// stored data names its component
	AEDesc stored = { typeNull, NULL };
	DescType storage = 0;
	CHECK(OSAStore(generic, script, typeOSAGenericStorage, kOSAModeNull, &stored) == noErr);
	CHECK(OSAGetStorageType(stored.dataHandle, &storage) == noErr && storage == kAppleScriptSubtype);
	subtype = 0;
	CHECK(OSAGetScriptingComponentFromStored(generic, &stored, &subtype) == noErr && subtype == kAppleScriptSubtype);
	OSAID loaded = kOSANullScript;
	CHECK(OSALoad(generic, &stored, kOSAModeNull, &loaded) == noErr && loaded != kOSANullScript);
	AEDisposeDesc(&stored);
	AEDesc junk;
	AECreateDesc(typeOSAGenericStorage, "abcdefgh", 8, &junk);
	CHECK(OSAGetScriptingComponentFromStored(generic, &junk, &subtype) == errOSABadStorageType);
	CHECK(OSALoad(generic, &junk, kOSAModeNull, &loaded) == errOSABadStorageType);
	AEDisposeDesc(&junk);
	AEDesc text;
	AECreateDesc(typeUTF8Text, "1", 1, &text);
	CHECK(OSAGetScriptingComponentFromStored(generic, &text, &subtype) == noErr && subtype == typeUTF8Text);
	AEDisposeDesc(&text);

	// script errors, contexts, DoScript, copies and script information pass through
	compile(generic, "set", &err);
	CHECK(err == errOSAScriptError);
	AEDesc d = { typeNull, NULL };
	SInt32 number = 0;
	CHECK(OSAScriptError(generic, kOSAErrorNumber, typeSInt32, &d) == noErr);
	AEGetDescData(&d, &number, sizeof(number));
	AEDisposeDesc(&d);
	CHECK(number == -2741);
	OSAID context = kOSANullScript;
	CHECK(OSAMakeContext(generic, NULL, kOSANullScript, &context) == noErr && context != kOSANullScript);
	AEDesc source, result = { typeNull, NULL };
	AECreateDesc(typeUTF8Text, "2 + 3", 5, &source);
	CHECK(OSADoScript(generic, &source, context, typeUTF8Text, kOSAModeNull, &result) == noErr);
	char five = 0;
	CHECK(AEGetDescDataSize(&result) == 1 && AEGetDescData(&result, &five, 1) == noErr && five == '5');
	AEDisposeDesc(&result);
	AEDisposeDesc(&source);
	OSAID copy = kOSANullScript;
	CHECK(OSACopyID(generic, script, &copy) == noErr && copy != kOSANullScript && copy != script);
	long canGetSource = 0;
	CHECK(OSAGetScriptInfo(generic, script, kOSACanGetSource, &canGetSource) == noErr && canGetSource == 1);
	CHECK(OSADispose(generic, script) == noErr);
	CHECK(OSADispose(generic, script) == errOSAInvalidID);

	CHECK(CloseComponent(generic) == noErr);
	printf("%s\n", failures ? "FAILED" : "ALL PASSED");
	return failures != 0;
}
