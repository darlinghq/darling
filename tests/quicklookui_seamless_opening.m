// Copyright (C) 2026 Darling Developers
//
// Verifies +[QLSeamlessDocumentOpener isSeamlesslyOpeningDocuments] is a class
// method returning BOOL (NO at rest), is not an instance method, and does not
// trigger stub forwarding.
#import <Foundation/Foundation.h>
#import <dlfcn.h>
#import <objc/message.h>
#import <objc/runtime.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;

#define CHECK(cond, ...) do { \
	if (!(cond)) { \
		printf("FAIL line %d: ", __LINE__); \
		printf(__VA_ARGS__); \
		printf("\n"); \
		failures++; \
	} \
} while (0)

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		int errPipe[2] = {-1, -1};
		int savedStderr = -1;
		if (pipe(errPipe) == 0) {
			fflush(stderr);
			savedStderr = dup(STDERR_FILENO);
			if (savedStderr >= 0) {
				dup2(errPipe[1], STDERR_FILENO);
			}
			close(errPipe[1]);
			errPipe[1] = -1;
			fcntl(errPipe[0], F_SETFL, O_NONBLOCK);
		}

		if (!dlopen("/System/Library/Frameworks/QuickLookUI.framework/QuickLookUI", RTLD_NOW)) {
			if (savedStderr >= 0) {
				dup2(savedStderr, STDERR_FILENO);
				close(savedStderr);
			}
			if (errPipe[0] >= 0)
				close(errPipe[0]);
			printf("FAIL: dlopen QuickLookUI: %s\n", dlerror());
			return 1;
		}

		Class cls = objc_getClass("QLSeamlessDocumentOpener");
		CHECK(cls != Nil, "QLSeamlessDocumentOpener class not found");
		if (cls != Nil) {
			SEL sel = sel_registerName("isSeamlesslyOpeningDocuments");
			Method classMethod = class_getClassMethod(cls, sel);
			Method instanceMethod = class_getInstanceMethod(cls, sel);
			CHECK(classMethod != NULL, "+isSeamlesslyOpeningDocuments class method missing");
			CHECK(instanceMethod == NULL, "-isSeamlesslyOpeningDocuments must not be an instance method");
			if (classMethod != NULL) {
				const char *types = method_getTypeEncoding(classMethod);
				CHECK(types != NULL && (types[0] == 'B' || types[0] == 'c'),
				      "expected BOOL return encoding, got %s", types ? types : "(null)");
			}

			CHECK([cls respondsToSelector: sel] == YES,
			      "[QLSeamlessDocumentOpener respondsToSelector:@selector(isSeamlesslyOpeningDocuments)] was NO");

			BOOL (*sendBool)(id, SEL) = (BOOL (*)(id, SEL))objc_msgSend;
			CHECK(sendBool((id)cls, sel) == NO,
			      "+isSeamlesslyOpeningDocuments must be NO at rest");

			id (*sendForURL)(id, SEL, NSURL *) = (id (*)(id, SEL, NSURL *))objc_msgSend;
			id opener = sendForURL((id)cls, sel_registerName("seamlessDocumentOpenerForURL:"),
			                       [NSURL fileURLWithPath: @"/tmp"]);
			CHECK(opener != nil, "seamlessDocumentOpenerForURL: returned nil");
			if (opener != nil) {
				CHECK([opener respondsToSelector: sel] == NO,
				      "[opener respondsToSelector:@selector(isSeamlesslyOpeningDocuments)] was YES");

				__block BOOL activeDuringBlock = NO;
				void (*sendShow)(id, SEL, id, NSRect, void (^)(void)) =
					(void (*)(id, SEL, id, NSRect, void (^)(void)))objc_msgSend;
				sendShow(opener, sel_registerName("showWindow:contentFrame:withBlock:"),
				         nil, NSMakeRect(0, 0, 0, 0), ^{
					activeDuringBlock = sendBool((id)cls, sel);
				});
				CHECK(activeDuringBlock == YES,
				      "+isSeamlesslyOpeningDocuments should be YES during showWindow block");
			}
			CHECK(sendBool((id)cls, sel) == NO,
			      "+isSeamlesslyOpeningDocuments must return to NO at rest");
		}

		if (savedStderr >= 0) {
			fflush(stderr);
			dup2(savedStderr, STDERR_FILENO);
			close(savedStderr);
			savedStderr = -1;
		}
		if (errPipe[0] >= 0) {
			char buf[4096];
			ssize_t n = read(errPipe[0], buf, sizeof(buf) - 1);
			close(errPipe[0]);
			errPipe[0] = -1;
			if (n > 0) {
				buf[n] = '\0';
				fwrite(buf, 1, (size_t)n, stderr);
				CHECK(strstr(buf, "Stub called:") == NULL,
				      "unexpected stub forwarding output: %s", buf);
			}
		}
	}
	printf(failures ? "FAIL: %d\n" : "PASS\n", failures);
	return failures ? 1 : 0;
}
