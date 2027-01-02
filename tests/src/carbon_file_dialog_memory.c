// Copyright (C) 2027 Lubos Dolezel
//
// The panels of file dialogs are freed in a program that gets its events from the Carbon Event Manager: each dialog
// lets go of the one before, so at most the last one is left.

#include <Carbon/Carbon.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdio.h>

#define DIALOGS 6

static IMP panelDealloc;
static int gone, shown;

static void countDealloc(id self, SEL selector)
{
	gone++;
	((void (*)(id, SEL)) panelDealloc)(self, selector);
}

static void cancelPanel(CFRunLoopTimerRef timer, void* info)
{
	id application = ((id (*)(id, SEL)) objc_msgSend)((id) objc_getClass("NSApplication"), sel_registerName("sharedApplication"));
	id panel = ((id (*)(id, SEL)) objc_msgSend)(application, sel_registerName("modalWindow"));

	if (panel == NULL)
		return;
	if (panelDealloc == NULL)
	{
		Class panelClass = objc_getClass("NSOpenPanel");
		SEL selector = sel_registerName("dealloc");

		panelDealloc = class_getMethodImplementation(panelClass, selector);
		if (!class_addMethod(panelClass, selector, (IMP) countDealloc, "v@:"))
			method_setImplementation(class_getInstanceMethod(panelClass, selector), (IMP) countDealloc);
	}
	shown++;
	((void (*)(id, SEL, id)) objc_msgSend)(panel, sel_registerName("cancel:"), NULL);
}

static pascal void navigationEvent(NavEventCallbackMessage message, NavCBRecPtr parameters, void* info)
{
}

int main(void)
{
	NavEventUPP callback = NewNavEventUPP(navigationEvent);
	CFStringRef mode = CFSTR("NSModalPanelRunLoopMode");
	int i, k, failed;

	for (i = 0; i < DIALOGS; i++)
	{
		CFRunLoopTimerRef timer = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent() + 0.3, 0.3, 0, 0, cancelPanel, NULL);
		NavDialogOptions options;
		NavReplyRecord reply;
		EventRef event;
		OSErr error;

		CFRunLoopAddTimer(CFRunLoopGetCurrent(), timer, mode);
		NavGetDefaultDialogOptions(&options);
		error = NavGetFile(NULL, &reply, &options, callback, NULL, NULL, NULL, NULL);
		CFRunLoopTimerInvalidate(timer);
		CFRelease(timer);
		if (error != userCanceledErr)
		{
			printf("FAIL: dialog %d: error %d\n", i, error);
			return 1;
		}
		for (k = 0; k < 20; k++)
			if (ReceiveNextEvent(0, NULL, 0.01, true, &event) == noErr)
			{
				SendEventToEventTarget(event, GetEventDispatcherTarget());
				ReleaseEvent(event);
			}
	}
	DisposeNavEventUPP(callback);
	failed = shown < DIALOGS || gone < DIALOGS - 1;
	printf("%s: %d dialogs, %d panels freed\n", failed ? "FAIL" : "PASS", shown, gone);
	return failed;
}
