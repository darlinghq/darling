// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

static Boolean enabled;

static void debug_option(SInt32 selector, UInt32 command, Boolean* state)
{
	if (selector == 1 && command == kGetDebugOption)
		*state = enabled;
	if (selector == 1 && command == kSetDebugOption)
		enabled = *state;
}

static void break_caught(int signal_number)
{
	_exit(0);
}

int main(void)
{
	const OSType signature = 0x74657374;
	const UInt8 name[] = {4, 'T', 'e', 's', 't'};
	DebugComponentCallbackUPP callback = NewDebugComponentCallbackUPP(debug_option);
	CHECK(NewDebugComponent(signature, name, callback) == noErr);
	CHECK(NewDebugComponent(signature, name, callback) == debuggingDuplicateSignatureErr);
	CHECK(NewDebugOption(signature, 1, name) == noErr);
	OSType found = 0;
	for (UInt32 i = 1; i < 4096; ++i)
	{
		CHECK(GetDebugComponentInfo(i, &found, NULL) == noErr);
		if (found == signature)
			break;
	}
	CHECK(found == signature);
	CHECK(SetDebugOptionValue(signature, 1, true) == noErr);
	Boolean state = false;
	SInt32 selector = 0;
	CHECK(GetDebugOptionInfo(1, signature, &selector, NULL, &state) == noErr && selector == 1 && state);
	// The component goes, and the call still reports a bad signature
	CHECK(DisposeDebugComponent(signature) == debuggingInvalidSignatureErr);
	CHECK(NewDebugComponent(signature, name, callback) == noErr);
	CHECK(GetDebugOptionInfo(0, signature, &selector, NULL, &state) == debuggingNoMatchErr);
	DisposeDebugComponentCallbackUPP(callback);

	SysPPtr prefs = GetSysPPtr();
	// The documented record. Mac OS X 10.14 does not pass this: it returns NULL
	CHECK(prefs != NULL && GetSysPPtr() == prefs);
	MachineLocation location = {0};
	ReadLocation(&location);
	WriteLocation(&location);
	MachineLocation read = {0};
	ReadLocation(&read);
	CHECK(read.latitude == location.latitude && read.longitude == location.longitude);

	LongDateTime seconds = 0;
	LongDateRec date = {0};
	date.ld.year = 2000;
	date.ld.month = 2;
	date.ld.day = 29;
	CHECK(ValidDate(&date, (1L << yearField) | (1L << monthField) | (1L << dayField), &seconds) == validDateFields);
	date.ld.day = 30;
	CHECK(ValidDate(&date, (1L << monthField) | (1L << dayField), &seconds) == dayField);

	CFragSystem7Locator locator = {0};
	locator.where = kMemoryCFragLocator;
	CHECK(ConvertBundlePreLocator(&locator) != noErr);
	CHECK(scalbl(0.5, 2.0) == 2.0);

	char integer[] = "42";
	TokenRec tokens[1];
	TokenBlock block = {0};
	block.source = integer;
	block.sourceLength = sizeof(integer) - 1;
	block.tokenList = (Ptr) tokens;
	block.tokenLength = 1;
	CHECK(IntlTokenize(&block) == tokenOK && block.tokenCount == 1);
	CHECK(tokens[0].theToken == tokenNumeric && tokens[0].length == 2);
	block.tokenLength = 0;
	CHECK(IntlTokenize(&block) == tokenOverflow);

	// A literal is its delimiters and its content; without a decimal code a period stands alone
	char literal[] = "\"b c\" 2.5";
	TokenRec parts[8];
	TokenBlock quoted = {0};
	quoted.source = literal;
	quoted.sourceLength = sizeof(literal) - 1;
	quoted.tokenList = (Ptr) parts;
	quoted.tokenLength = 8;
	quoted.leftDelims[0] = quoted.rightDelims[0] = token2Quote;
	CHECK(IntlTokenize(&quoted) == tokenOK && quoted.tokenCount == 7);
	CHECK(parts[0].theToken == tokenLeftLit && parts[1].theToken == tokenLiteral && parts[1].length == 3);
	CHECK(parts[2].theToken == tokenRightLit && parts[4].theToken == tokenNumeric && parts[5].theToken == tokenPeriod);
	quoted.decimalCode = tokenPeriod;
	CHECK(IntlTokenize(&quoted) == tokenOK && quoted.tokenCount == 5);
	CHECK(parts[4].theToken == tokenRealNum && parts[4].length == 3);
	quoted.sourceLength = 1;
	CHECK(IntlTokenize(&quoted) == badDelim && quoted.tokenCount == 1);

	pid_t child = fork();
	CHECK(child >= 0);
	if (!child)
	{
		signal(SIGTRAP, break_caught);
		signal(SIGABRT, break_caught);
		SysBreakFunc(name);
		_exit(0);
	}
	int status;
	CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
	return 0;
}
