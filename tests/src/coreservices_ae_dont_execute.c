// An Apple event that an application sends itself with kAEDontExecute is for a recorder only: AESend succeeds and no handler
// runs. The same event without the mode runs the handler. Contract: Inside Macintosh: Interapplication Communication,
// "Recording Apple Events"; AEDataModel.h.
#include <CoreServices/CoreServices.h>
#include <stdio.h>

static int calls;

static OSErr handler(const AppleEvent* event, AppleEvent* reply, SRefCon refcon)
{
	(void) event;
	(void) reply;
	(void) refcon;
	calls++;
	return noErr;
}

int main(void)
{
	ProcessSerialNumber current = { 0, 2 }; // kCurrentProcess (HIServices/Processes.h)
	AEDesc target = { typeNull, NULL };
	AppleEvent event = { typeNull, NULL }, reply = { typeNull, NULL };
	OSStatus err;
	int failures = 0;

	AEInstallEventHandler('Test', 'Ping', NewAEEventHandlerUPP(handler), 0, false);
	err = AECreateDesc(typeProcessSerialNumber, &current, sizeof current, &target);
	if (err == noErr)
		err = AECreateAppleEvent('Test', 'Ping', &target, kAutoGenerateReturnID, kAnyTransactionID, &event);
	if (err != noErr) {
		printf("FAIL: cannot make the event (%d)\n", (int) err);
		return 1;
	}

	err = AESend(&event, &reply, kAENoReply | kAEDontExecute, kAENormalPriority, kAEDefaultTimeout, NULL, NULL);
	if (err != noErr || calls != 0) {
		printf("FAIL: kAEDontExecute: AESend %d, handler calls %d\n", (int) err, calls);
		failures++;
	}
	AEDisposeDesc(&reply);

	err = AESend(&event, &reply, kAENoReply, kAENormalPriority, kAEDefaultTimeout, NULL, NULL);
	if (err != noErr || calls != 1) {
		printf("FAIL: without it: AESend %d, handler calls %d\n", (int) err, calls);
		failures++;
	}
	AEDisposeDesc(&reply);
	AEDisposeDesc(&event);
	AEDisposeDesc(&target);
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
