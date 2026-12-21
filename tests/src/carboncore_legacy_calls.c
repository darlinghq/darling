// Calls of the Script Manager, the Text Encoding Converter, the Unicode utilities, the low-memory globals and the
// Component Manager that Apple's libraries bind to: the sniffer reports its missing tables, the type select finds the
// closest item, the text breaks follow Unicode, the low-memory values are kept, a component keeps its refcon.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static const char* const kItems[] = { "Apple", "banana", "Cherry", "date", "elderberry" };

static Boolean itemString(UInt32 index, void* list, void* refcon, CFStringRef* out, UCTypeSelectOptions* options)
{
	(void) list; (void) refcon; (void) options;
	if (index >= sizeof kItems / sizeof kItems[0])
		return false;
	*out = CFStringCreateWithCString(NULL, kItems[index], kCFStringEncodingUTF8);
	*options = kUCTSOptionsReleaseStringMask;
	return true;
}

static ComponentResult entry(ComponentParameters* cp, Handle storage)
{
	(void) cp; (void) storage;
	return 0;
}

int main(void)
{
	// Script Manager
	CHECK(SetScriptVariable(0, 0, 1) == 0);
	CHECK(SetScriptManagerVariable(0, 0x1000) == 0);
	ScriptCode script = -1;
	LangCode language = 0;
	CHECK(GetScriptInfoFromTextEncoding(kTextEncodingMacRoman, &script, &language) == noErr && script == 0);
	TextEncoding encoding = 0;
	CHECK(GetTextEncodingFromScriptInfo(0, 0, 0, &encoding) == noErr && GetTextEncodingBase(encoding) == kTextEncodingMacRoman);
	CHECK(GetScriptInfoFromTextEncoding(kTextEncodingUnicodeDefault, &script, &language) == paramErr);

	// Text Encoding Converter
	ItemCount count = 0, actual = 0;
	CHECK(TECCountAvailableTextEncodings(&count) == noErr && count >= 4);
	TextEncoding list[32];
	CHECK(TECGetAvailableTextEncodings(list, 32, &actual) == noErr && actual == count);
	CHECK(TECCountMailTextEncodings(0, &count) == kTECMissingTableErr && count == 0);
	TECSnifferObjectRef sniffer = (TECSnifferObjectRef) 1;
	CHECK(TECCreateSniffer(&sniffer, list, 2) == kTECMissingTableErr && sniffer == NULL);
	CHECK(TECDisposeSniffer(NULL) == paramErr);

	// Unicode type select
	UCTypeSelectRef select = NULL;
	CHECK(UCTypeSelectCreateSelector(0, 0, (kUCCollateComposeInsensitiveMask | kUCCollateWidthInsensitiveMask), &select) == noErr && select != NULL);
	UInt32 closest = 99;
	CHECK(UCTypeSelectFindItem(select, 5, NULL, NULL, itemString, &closest) == kUCTSNoKeysAddedToObjectErr);
	Boolean update = false;
	CFStringRef c = CFSTR("c");
	CHECK(UCTypeSelectAddKeyToSelector(select, c, 10.0, &update) == noErr && update);
	CHECK(UCTypeSelectFindItem(select, 5, NULL, NULL, itemString, &closest) == noErr && closest == 2);
	CHECK(UCTypeSelectAddKeyToSelector(select, CFSTR("x"), 10.5, &update) == noErr && update);	// "cx" sorts after "Cherry": the next item is "date"
	CHECK(UCTypeSelectFindItem(select, 5, NULL, NULL, itemString, &closest) == noErr && closest == 3);
	CHECK(UCTypeSelectWouldResetBuffer(select, CFSTR("x"), 12.0));
	CHECK(!UCTypeSelectWouldResetBuffer(select, CFSTR("x"), 10.9));
	CHECK(UCTypeSelectAddKeyToSelector(select, CFSTR("z"), 20.0, &update) == noErr && update);	// after the timeout: "z" alone
	CHECK(UCTypeSelectFindItem(select, 5, NULL, NULL, itemString, &closest) == noErr && closest == 4);	// none after it: the last item
	CHECK(UCTypeSelectAddKeyToSelector(select, CFSTR("\x08"), 20.1, &update) == noErr && !update);
	CHECK(UCTypeSelectFindItem(select, 5, NULL, NULL, itemString, &closest) == kUCTSNoKeysAddedToObjectErr);
	CHECK(UCTypeSelectReleaseSelector(&select) == noErr && select == NULL);

	// Text breaks
	TextBreakLocatorRef locator = NULL;
	CHECK(UCCreateTextBreakLocator(0, 0, kUCTextBreakWordMask | kUCTextBreakParagraphMask, &locator) == noErr);
	UniChar text[] = { 'h', 'e', 'l', 'l', 'o', ' ', 'w', 'o', 'r', 'l', 'd', '\n', 'x' };
	UniCharArrayOffset offset = 99;
	CHECK(UCFindTextBreak(locator, kUCTextBreakWordMask, kUCTextBreakIterateMask, text, 13, 0, &offset) == noErr && offset == 5);
	CHECK(UCFindTextBreak(locator, kUCTextBreakWordMask, kUCTextBreakIterateMask | kUCTextBreakGoBackwardsMask, text, 13, 11, &offset) == noErr && offset == 6);
	CHECK(UCFindTextBreak(locator, kUCTextBreakParagraphMask, kUCTextBreakIterateMask, text, 13, 0, &offset) == noErr && offset == 12);
	CHECK(UCFindTextBreak(locator, kUCTextBreakLineMask, 0, text, 13, 0, &offset) == kUCTextBreakLocatorMissingType);
	CHECK(UCDisposeTextBreakLocator(&locator) == noErr && locator == NULL);

	// low-memory globals
	LMSetApFontID(21);
	CHECK(LMGetApFontID() == 21 && LMGetApFontIDNoInit() == 21);
	LMSetSysFontFam(3);
	CHECK(LMGetSysFontFamNoInit() == 3);
	CHECK(LMGetIntlSpec() != NULL);

	// Pascal strings
	const unsigned char pstr[] = { 5, 'h', 'e', 'l', 'l', 'o' };
	CHECK(PLstrchr(pstr, 'l') == pstr + 3 && PLstrchr(pstr, 'z') == NULL && PLstrchr(pstr, 5) == NULL);

	// Component Manager
	ComponentDescription cd = { 'abcd', 'efgh', 'ijkl', 0, 0 };
	Component component = RegisterComponent(&cd, entry, 0, NULL, NULL, NULL);
	CHECK(component != NULL);
	CHECK(GetComponentRefcon(component) == 0);
	SetComponentRefcon(component, 1234);
	CHECK(GetComponentRefcon(component) == 1234);
	CHECK(GetComponentRefcon((Component) 0x7777) == 0);
	CHECK(NewComponentFunctionUPP((ProcPtr) entry, 0) == (ComponentFunctionUPP) entry);
	UnregisterComponent(component);

	if (g_failures)
		return 1;
	printf("OK\n");
	return 0;
}
