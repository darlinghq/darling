/* Copyright (C) 2026 Lubos Dolezel */
#include <LaunchServices/LaunchServicesPriv.h>
#include <mach/mach.h>
#include <assert.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static audit_token_t own_token(void)
{
	audit_token_t token;
	mach_msg_type_number_t count = TASK_AUDIT_TOKEN_COUNT;
	assert(task_info(mach_task_self(), TASK_AUDIT_TOKEN, (task_info_t)&token, &count) == KERN_SUCCESS);
	assert(count == TASK_AUDIT_TOKEN_COUNT);
	return token;
}

static void check_in(audit_token_t token)
{
	assert(!_LSCopyLSASNForAuditToken(kLSDefaultSessionID, token));

	CFDictionaryRef application = CFDictionaryCreate(NULL, NULL, NULL, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFDictionaryRef result = _LSApplicationCheckIn(kLSDefaultSessionID, application);
	CFRelease(application);
	assert(result && CFDictionaryGetValue(result, _kLSASNKey));
	CFRelease(result);
}

static void check_lookup(audit_token_t token, pid_t pid)
{
	LSASNRef asn = _LSCopyLSASNForAuditToken(kLSDefaultSessionID, token);
	assert(asn);
	UInt32 high, low;
	assert(_LSASNExtractHighAndLowParts(asn, &high, &low));
	assert(high == 0 && low == (UInt32)pid);
	CFRelease(asn);
}

int main(void)
{
	int identity[2], complete[2];
	assert(pipe(identity) == 0 && pipe(complete) == 0);
	pid_t child = fork();
	assert(child >= 0);
	if (child == 0) {
		close(identity[0]);
		close(complete[1]);
		audit_token_t token = own_token();
		check_in(token);
		assert(write(identity[1], &token, sizeof(token)) == sizeof(token));
		char byte;
		assert(read(complete[0], &byte, 1) == 0);
		_exit(0);
	}

	close(identity[1]);
	close(complete[0]);
	audit_token_t child_token;
	assert(read(identity[0], &child_token, sizeof(child_token)) == sizeof(child_token));
	close(identity[0]);
	check_lookup(child_token, child);

	audit_token_t self = own_token();
	check_in(self);
	check_lookup(self, getpid());
	assert(!_LSCopyLSASNForAuditToken(0, self));

	audit_token_t invalid = self;
	invalid.val[7] ^= 0x10000;
	assert(!_LSCopyLSASNForAuditToken(kLSDefaultSessionID, invalid));
	assert(!_LSCopyLSASNForAuditToken(kLSDefaultSessionID, (audit_token_t){{0}}));

	close(complete[1]);
	int status;
	assert(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
	assert(!_LSCopyLSASNForAuditToken(kLSDefaultSessionID, child_token));

	puts("PASS: audit-token ASN check-in, peer lookup, generation, and exit");
}
