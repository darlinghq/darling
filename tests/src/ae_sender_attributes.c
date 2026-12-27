// Copyright (C) 2026 Darling contributors
//
// AE: a received Apple event names its sender in keySenderPIDAttr and keySenderAuditTokenAttr. Both come from the
// system: what a sender puts into its own event (or reply) under these keywords is not kept.
//  - an event of another process, its reply, and an event of a process to itself, each plain and forged;
//  - the initial event of an application that is still starting names the process that opened it, also when that
//    process has become another program meanwhile: the process ID is the same then, the token is not;
//  - the open-application event of a plain launch names the application itself;
//  - in Darling, only launchservicesd is believed about the sender of an event it passes on (LSDProtocol.h).
// Contract: AEDataModel.h; the values and the descriptor types were observed on macOS 26.7.3.
// Runs without arguments, on x86_64 and i386, and on macOS. The checks of launchservicesd's protocol need -DDARLING, which
// Darling's build defines. The other modes are for the processes it starts; one that ends by itself is a failure.
#include <CoreServices/CoreServices.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <mach/mach.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <objc/message.h>
#include <objc/runtime.h>
#ifdef DARLING
#include <xpc/xpc.h>
#include "../../src/frameworks/CoreServices/src/LaunchServices/LSDMach.c"
#endif

#define kClass 'tstC'
#define kBundleID "org.darlinghq.test.ae-sender"
#define kEnd 'end ' // the last record of the application

typedef struct Record {
	AEEventID eventID;
	OSErr pidError, tokenError;
	DescType pidType, tokenType;
	UInt32 pid;
	UInt32 tokenSize;
	audit_token_t token;
} Record;

static int g_failures, g_output = -1;

static audit_token_t ownToken(void)
{
	audit_token_t token = { { 0 } };
	mach_msg_type_number_t count = TASK_AUDIT_TOKEN_COUNT;
	task_info(mach_task_self(), TASK_AUDIT_TOKEN, (task_info_t) &token, &count);
	return token;
}

static Record readSender(const AppleEvent* event)
{
	Record record = { 0 };
	DescType type;
	Size size = 0;
	AEGetAttributePtr(event, keyEventIDAttr, typeType, &type, &record.eventID, sizeof(record.eventID), &size);
	record.pidError = AEGetAttributePtr(event, keySenderPIDAttr, typeWildCard, &record.pidType, &record.pid,
		sizeof(record.pid), &size);
	size = 0;
	record.tokenError = AEGetAttributePtr(event, keySenderAuditTokenAttr, typeWildCard, &record.tokenType, &record.token,
		sizeof(record.token), &size);
	record.tokenSize = (UInt32) size;
	return record;
}

static void checkSender(const char* what, const Record* got, const audit_token_t* want)
{
	Boolean ok;
	if (want == NULL)
		ok = got->pidError == errAEDescNotFound && got->tokenError == errAEDescNotFound;
	else
		ok = got->pidError == noErr && got->pidType == typeUInt32 && got->pid == want->val[5] && got->tokenError == noErr &&
			got->tokenType == typeAuditToken && got->tokenSize == sizeof(*want) &&
			memcmp(&got->token, want, sizeof(*want)) == 0;
	printf("%s: %s: 'spid' %d pid %d, 'tokn' %d pid %d version %d; sender ", ok ? "PASS" : "FAIL", what, got->pidError,
		(int) got->pid, got->tokenError, (int) got->token.val[5], (int) got->token.val[7]);
	if (want)
		printf("pid %d version %d\n", (int) want->val[5], (int) want->val[7]);
	else
		printf("not known\n");
	fflush(stdout);
	if (!ok)
		g_failures++;
}

static void expect(Boolean ok, const char* what)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		fflush(stdout);
		g_failures++;
	}
}

// Claims that process 1 sent the event
static void forge(AppleEvent* event)
{
	UInt32 pid = 1;
	audit_token_t token = { { 0, 0, 0, 0, 0, 1, 0, 1 } };
	expect(AEPutAttributePtr(event, keySenderPIDAttr, typeUInt32, &pid, sizeof(pid)) == noErr &&
		AEPutAttributePtr(event, keySenderAuditTokenAttr, typeAuditToken, &token, sizeof(token)) == noErr,
		"the attributes cannot be put into an event");
}

static AppleEvent createEvent(AEEventClass eventClass, AEEventID eventID, pid_t pid, Boolean forged)
{
	AEDesc target;
	AppleEvent event;
	SInt32 value = pid;
	AECreateDesc(typeKernelProcessID, &value, sizeof(value), &target);
	AECreateAppleEvent(eventClass, eventID, &target, kAutoGenerateReturnID, kAnyTransactionID, &event);
	AEDisposeDesc(&target);
	if (forged)
		forge(&event);
	return event;
}

static OSStatus sendAndWait(pid_t pid, AEEventID eventID, Boolean forged, AppleEvent* reply)
{
	// kAEDoNotPromptForUserConsent: macOS answers with an error where it would ask the user
	AppleEvent event = createEvent(kClass, eventID, pid, forged);
	OSStatus status = AESendMessage(&event, reply, kAEWaitReply | kAENeverInteract | 0x00020000, 10 * 60);
	AEDisposeDesc(&event);
	return status;
}

// Writes down the sender of each event and forges the reply
static OSErr recordEvent(const AppleEvent* event, AppleEvent* reply, SRefCon refcon)
{
	Record record = readSender(event);
	if (reply != NULL && reply->descriptorType != typeNull)
		forge(reply);
	write(g_output, &record, sizeof(record));
	return noErr;
}

static void processMessage(CFMachPortRef port, void* message, CFIndex size, void* info)
{
	OSStatus (*process)(mach_msg_header_t*) = dlsym(RTLD_DEFAULT, "AEProcessMessage");
	process(message);
}

// Installs the handler. macOS delivers events only to a program that connected as an application, and this one takes them
// from its event port; Darling has no such port and needs neither. Returns whether there is one.
static Boolean installHandlers(void)
{
	AEInstallEventHandler(kClass, typeWildCard, recordEvent, 0, false);
	mach_port_t (*eventPort)(void) = dlsym(RTLD_DEFAULT, "AEGetRegisteredMachPort");
	if (eventPort == NULL)
		return false;
	dlopen("/System/Library/Frameworks/AppKit.framework/AppKit", RTLD_NOW);
	Boolean (*load)(void) = dlsym(RTLD_DEFAULT, "NSApplicationLoad");
	load();
	CFMachPortRef port = CFMachPortCreateWithPort(NULL, eventPort(), processMessage, NULL, NULL);
	CFRunLoopAddSource(CFRunLoopGetMain(), CFMachPortCreateRunLoopSource(NULL, port, 0), kCFRunLoopCommonModes);
	return true;
}

static void endApplication(CFRunLoopTimerRef timer, void* info)
{
	Record record = { kEnd };
	write(g_output, &record, sizeof(record));
	_exit(0);
}

static pid_t start(const char* self, const char* mode, const char* argument, int* outFd)
{
	int fds[2];
	char number[16];
	pipe(fds);
	snprintf(number, sizeof(number), "%d", fds[1]);
	pid_t pid = fork();
	if (pid == 0) {
		close(fds[0]);
		execl(self, self, mode, number, argument, NULL);
		_exit(127);
	}
	close(fds[1]);
	*outFd = fds[0];
	return pid;
}

static void stop(pid_t pid, int fd)
{
	int status = 0;
	char what[100];
	kill(pid, SIGKILL);
	waitpid(pid, &status, 0);
	close(fd);
	snprintf(what, sizeof(what), "a helper ended by itself (wait status %#x)", status);
	expect(WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL, what);
}

static void expectRecord(const char* what, int fd, const audit_token_t* want)
{
	Record record;
	if (read(fd, &record, sizeof(record)) == sizeof(record))
		checkSender(what, &record, want);
	else
		expect(false, what);
}

// --- Events between two processes, and to the own process ---

static void testDirect(const char* self)
{
	int fd;
	audit_token_t me = ownToken(), receiver;
	pid_t pid = start(self, "receive", NULL, &fd);
	AppleEvent reply;
	read(fd, &receiver, sizeof(receiver));

	for (int forged = 0; forged < 2; forged++) {
		expect(sendAndWait(pid, 'dirc', forged, &reply) == noErr, "sending to the other process");
		expectRecord(forged ? "forged event of another process" : "event of another process", fd, &me);
		Record record = readSender(&reply);
		checkSender("its reply, forged by the receiver", &record, &receiver);
		AEDisposeDesc(&reply);
	}
	stop(pid, fd);

	int fds[2];
	pipe(fds);
	g_output = fds[1];
	AEInstallEventHandler(kClass, typeWildCard, recordEvent, 0, false);
	for (int forged = 0; forged < 2; forged++) {
		AppleEvent event = createEvent(kClass, 'self', getpid(), forged);
		AESendMessage(&event, &reply, kAEWaitReply, 10 * 60);
		expectRecord(forged ? "forged event to itself" : "event to itself", fds[0], &me);
		AEDisposeDesc(&event);
		AEDisposeDesc(&reply);
	}
	close(fds[0]);
	close(fds[1]);
	g_output = -1;
}

// --- The first event of an application that is starting ---

static OSStatus openApplication(const char* app, const AppleEvent* event)
{
	FSRef ref;
	OSStatus status = FSPathMakeRef((const UInt8*) app, &ref, NULL);
	LSApplicationParameters parameters = { 0, kLSLaunchDontSwitch | kLSLaunchNewInstance, &ref, NULL, NULL, NULL,
		(AppleEvent*) event };
	return status == noErr ? LSOpenApplication(&parameters, NULL) : status;
}

static Boolean writeText(const char* path, const char* text)
{
	FILE* file = fopen(path, "w");
	if (file == NULL)
		return false;
	fputs(text, file);
	return fclose(file) == 0;
}

// Waits until the application has ended: its log has its own token, a record for each event, and one for its end
static void expectLogged(const char* what, const char* log, AEEventID eventID, const audit_token_t* want)
{
	Boolean found = false, ended = false;
	for (int i = 0; i < 150 && !ended; i++) {
		audit_token_t application;
		Record record, event;
		FILE* file;
		usleep(100000);
		if ((file = fopen(log, "r")) == NULL)
			continue;
		found = false;
		if (fread(&application, sizeof(application), 1, file) == 1)
			while (fread(&record, sizeof(record), 1, file) == 1) {
				if (!found && record.eventID == eventID) {
					found = true;
					event = record;
				}
				ended |= record.eventID == kEnd;
			}
		fclose(file);
		if (ended && found)
			checkSender(what, &event, want ? want : &application);
	}
	expect(ended, "the application ended by itself");
	expect(found, what);
	unlink(log);
}

static void testLaunch(const char* self)
{
	const char* temporary = getenv("TMPDIR");
	char dir[512], path[1024], log[1024], command[2048];
	snprintf(dir, sizeof(dir), "%s/ae_sender.XXXXXX", temporary ? temporary : "/tmp");
	if (mkdtemp(dir) == NULL) {
		expect(false, "no temporary directory");
		return;
	}
	snprintf(command, sizeof(command), "mkdir -p '%s/T.app/Contents/MacOS' && cp '%s' '%s/T.app/Contents/MacOS/T'", dir, self, dir);
	expect(system(command) == 0, "copying the program");
	snprintf(path, sizeof(path), "%s/T.app/Contents/Info.plist", dir);
	expect(writeText(path, "<?xml version=\"1.0\"?><plist version=\"1.0\"><dict><key>CFBundleIdentifier</key><string>" kBundleID
		"</string><key>CFBundleExecutable</key><string>T</string><key>CFBundlePackageType</key><string>APPL</string>"
		"<key>LSUIElement</key><true/></dict></plist>"), "writing the Info.plist");
	snprintf(path, sizeof(path), "%s/T.app", dir);
	snprintf(log, sizeof(log), "%s/log", dir);

	int fd;
	audit_token_t opener, later;
	OSStatus status = -1;
	pid_t pid = start(self, "open", path, &fd);
	read(fd, &opener, sizeof(opener));
	read(fd, &status, sizeof(status));
	expect(status == noErr, "LSOpenApplication with an initial event");
	read(fd, &later, sizeof(later));
	expect((pid_t) opener.val[5] == pid && later.val[5] == opener.val[5] && later.val[7] != opener.val[7],
		"the opener has not become another program with the same process ID");
#ifdef DARLING
	// (LSOpenApplication of macOS returns once the application has connected)
	expect(access(log, F_OK) != 0, "the application was ready before the opener was gone");
#endif
	expectLogged("initial event, its sender's process ID belongs to another program now", log, 'rapp', &opener);
	stop(pid, fd);

	expect(openApplication(path, NULL) == noErr, "LSOpenApplication");
	expectLogged("open-application event of a plain launch", log, kAEOpenApplication, NULL);

	snprintf(command, sizeof(command), "rm -r '%s'", dir);
	system(command);
}

// --- Events passed on by launchservicesd ---

#ifdef DARLING
static xpc_object_t request(xpc_connection_t connection, const char* op, pid_t pid)
{
	xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
	if (op != NULL)
		xpc_dictionary_set_string(message, LSD_KEY_OP, op);
	xpc_dictionary_set_int64(message, LSD_KEY_PID, pid);
	xpc_dictionary_set_int64(message, LSD_KEY_WAIT_MS, 5000);
	return message;
}

static void testRelay(const char* self)
{
	int fd;
	audit_token_t me = ownToken(), receiver;
	pid_t pid = start(self, "receive", NULL, &fd);
	read(fd, &receiver, sizeof(receiver));

	AppleEvent event = createEvent(kClass, 'rlay', pid, true);
	char flat[4096];
	Size size = 0;
	expect(AEFlattenDesc(&event, flat, sizeof(flat), &size) == noErr, "flattening");
	AEDisposeDesc(&event);
	audit_token_t claimed = { { 0, 0, 0, 0, 0, 1, 0, 1 } };

	xpc_connection_t server = xpc_connection_create_mach_service(LSD_SERVICE_NAME, NULL, 0);
	xpc_connection_set_event_handler(server, ^(xpc_object_t e) {});
	xpc_connection_resume(server);

	// To the receiver itself, as launchservicesd does it
	xpc_object_t message = request(server, LSD_OP_AE_LOOKUP, pid);
	xpc_object_t found = xpc_connection_send_message_with_reply_sync(server, message);
	xpc_release(message);
	xpc_object_t endpoint = xpc_dictionary_get_value(found, LSD_KEY_ENDPOINT);
	xpc_connection_t direct = xpc_connection_create_from_endpoint((xpc_endpoint_t) endpoint);
	xpc_connection_set_event_handler(direct, ^(xpc_object_t e) {});
	xpc_connection_resume(direct);
	message = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_data(message, LSD_KEY_EVENT, flat, size);
	xpc_dictionary_set_data(message, LSD_KEY_AUDIT_TOKEN, &claimed, sizeof(claimed));
	xpc_release(xpc_connection_send_message_with_reply_sync(direct, message));
	xpc_release(message);
	expectRecord("another process claims to pass on an event", fd, NULL);
	xpc_connection_cancel(direct);
	xpc_release(direct);
	xpc_release(found);

	// Through launchservicesd, which does not take the claim over
	message = request(server, LSD_OP_AE_QUEUE, pid);
	xpc_dictionary_set_data(message, LSD_KEY_EVENT, flat, size);
	xpc_dictionary_set_int64(message, LSD_KEY_EVENT_ID, 'rlay');
	xpc_dictionary_set_data(message, LSD_KEY_AUDIT_TOKEN, &claimed, sizeof(claimed));
	xpc_release(xpc_connection_send_message_with_reply_sync(server, message));
	xpc_release(message);
	expectRecord("event passed on by launchservicesd", fd, &me);

	// The Mach transport does not name the sender, and launchservicesd does not pass for it
	CFMutableDictionaryRef dictionary = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	lsdMachSetString(dictionary, LSD_KEY_OP, LSD_OP_AE_QUEUE);
	lsdMachSetInt64(dictionary, LSD_KEY_PID, pid);
	lsdMachSetInt64(dictionary, LSD_KEY_EVENT_ID, 'rlay');
	lsdMachSetData(dictionary, LSD_KEY_EVENT, flat, size);
	lsdMachSetData(dictionary, LSD_KEY_AUDIT_TOKEN, &claimed, sizeof(claimed));
	CFDictionaryRef answer = lsdMachCall(lsdMachServicePort(), LSD_MACH_MSGID_REQUEST, dictionary, MACH_PORT_NULL, 0, 5000, NULL);
	expect(answer != NULL && lsdMachGetInt64(answer, LSD_KEY_ERR) == 0, "queueing over the Mach transport");
	if (answer)
		CFRelease(answer);
	expectRecord("event queued over the Mach transport", fd, NULL);

	lsdMachSetString(dictionary, LSD_KEY_OP, LSD_OP_AE_LOOKUP);
	mach_port_t bridge = MACH_PORT_NULL;
	answer = lsdMachCall(lsdMachServicePort(), LSD_MACH_MSGID_REQUEST, dictionary, MACH_PORT_NULL, 0, 5000, &bridge);
	if (answer)
		CFRelease(answer);
	answer = lsdMachCall(bridge, LSD_MACH_MSGID_EVENT, dictionary, MACH_PORT_NULL, 0, 5000, NULL);
	expect(answer != NULL, "sending over the Mach transport");
	if (answer)
		CFRelease(answer);
	expectRecord("event sent over the Mach transport", fd, NULL);
	CFRelease(dictionary);

	stop(pid, fd);

	// A process that takes launchservicesd's name in its session is not asked by a receiver
	mach_port_t impostor = MACH_PORT_NULL;
	AppleEvent reply;
	struct { mach_msg_header_t header; char rest[4096]; } received;
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &impostor);
	mach_port_insert_right(mach_task_self(), impostor, impostor, MACH_MSG_TYPE_MAKE_SEND);
	if (bootstrap_register(bootstrap_port, LSD_SERVICE_NAME, impostor) == KERN_SUCCESS) {
		pid = start(self, "receive", NULL, &fd);
		read(fd, &receiver, sizeof(receiver));
		expect(sendAndWait(pid, 'impo', false, &reply) == noErr, "sending while another process has launchservicesd's name");
		expectRecord("event while another process has launchservicesd's name", fd, &me);
		expect(mach_msg(&received.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_LARGE, 0, sizeof(received), impostor,
			500, MACH_PORT_NULL) == MACH_RCV_TIMED_OUT, "the receiver asked the impostor");
		stop(pid, fd);
	}
	mach_port_mod_refs(mach_task_self(), impostor, MACH_PORT_RIGHT_RECEIVE, -1);
}
#endif

int main(int argc, char** argv)
{
	CFStringRef identifier = CFBundleGetIdentifier(CFBundleGetMainBundle());
	if (argc >= 3)
		g_output = atoi(argv[2]);
	audit_token_t token = ownToken();

	if (identifier != NULL && CFEqual(identifier, CFSTR(kBundleID))) {
		// The application: it is slow to connect, and to take events then, so that its first event has to wait for it
		char log[1024];
		CFURLRef bundle = CFBundleCopyBundleURL(CFBundleGetMainBundle());
		CFURLRef dir = CFURLCreateCopyDeletingLastPathComponent(NULL, bundle);
		CFURLGetFileSystemRepresentation(dir, true, (UInt8*) log, sizeof(log) - 4);
		strcat(log, "/log");
		sleep(2);
		g_output = open(log, O_WRONLY | O_CREAT | O_EXCL, 0600);
		write(g_output, &token, sizeof(token));
		AEInstallSpecialHandler(keyPreDispatch, recordEvent, false);
		Boolean macOS = installHandlers();
		sleep(1);
		CFRunLoopAddTimer(CFRunLoopGetMain(), CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent() + 2, 0, 0, 0,
			endApplication, NULL), kCFRunLoopCommonModes);
		id (*send)(id, SEL) = (id (*)(id, SEL)) objc_msgSend;
		if (macOS)
			send(send((id) objc_getClass("NSApplication"), sel_registerName("sharedApplication")), sel_registerName("run"));
		else
			CFRunLoopRun();
	} else if (argc >= 3 && strcmp(argv[1], "receive") == 0) {
		alarm(60);
		installHandlers();
		write(g_output, &token, sizeof(token));
		CFRunLoopRun();
	} else if (argc == 4 && strcmp(argv[1], "open") == 0) {
		AppleEvent event = createEvent(kCoreEventClass, 'rapp', getpid(), true);
		write(g_output, &token, sizeof(token));
		OSStatus status = openApplication(argv[3], &event);
		write(g_output, &status, sizeof(status));
		execl(argv[0], argv[0], "linger", argv[2], NULL);
	} else if (argc >= 3 && strcmp(argv[1], "linger") == 0) {
		alarm(60);
		write(g_output, &token, sizeof(token));
		pause();
	} else {
		alarm(100);
		testDirect(argv[0]);
		testLaunch(argv[0]);
#ifdef DARLING
		testRelay(argv[0]);
#else
		printf("built without -DDARLING: the checks of launchservicesd's protocol are left out\n");
#endif
		printf("%s\n", g_failures ? "FAIL" : "PASS: ae_sender_attributes");
		return g_failures != 0;
	}
	return 0;
}
