#include <HIToolbox/HIShortcuts.h>
#include <HIToolbox/CarbonEvents.h>
#include <CarbonCore/MacErrors.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>

/* Exported by HIToolbox on macOS but not declared in the public SDK headers. */
const CFStringRef kHISymbolicHotKeyCode = CFSTR("kHISymbolicHotKeyCode");
const CFStringRef kHISymbolicHotKeyModifiers = CFSTR("kHISymbolicHotKeyModifiers");
const CFStringRef kHISymbolicHotKeyEnabled = CFSTR("kHISymbolicHotKeyEnabled");

OSStatus CopySymbolicHotKeys(CFArrayRef *outHotKeyArray)
{
	if (outHotKeyArray == NULL)
		return paramErr;

	*outHotKeyArray = CFArrayCreate(kCFAllocatorDefault, NULL, 0, &kCFTypeArrayCallBacks);
	return *outHotKeyArray != NULL ? noErr : memFullErr;
}

typedef struct HotKeyModeRequest {
	struct HotKeyModeRequest *next;
	OptionBits mode;
} HotKeyModeRequest;

static pthread_mutex_t g_hotKeyModeLock = PTHREAD_MUTEX_INITIALIZER;
static HotKeyModeRequest *g_hotKeyModeTop = NULL;

/* Darling does not dispatch the system-wide symbolic hot keys controlled by
   these modes, so the stack tracks the public mode state without changing
   global input handling. */

void *PushSymbolicHotKeyMode(OptionBits inOptions)
{
	HotKeyModeRequest *request = malloc(sizeof(*request));
	if (request == NULL)
		return NULL;

	request->mode = inOptions;
	pthread_mutex_lock(&g_hotKeyModeLock);
	request->next = g_hotKeyModeTop;
	g_hotKeyModeTop = request;
	pthread_mutex_unlock(&g_hotKeyModeLock);
	return request;
}

void PopSymbolicHotKeyMode(void *inToken)
{
	if (inToken == NULL)
		return;

	pthread_mutex_lock(&g_hotKeyModeLock);
	HotKeyModeRequest **link = &g_hotKeyModeTop;
	while (*link != NULL && *link != inToken)
		link = &(*link)->next;
	if (*link != NULL) {
		HotKeyModeRequest *request = *link;
		*link = request->next;
		free(request);
	}
	pthread_mutex_unlock(&g_hotKeyModeLock);
}

OptionBits GetSymbolicHotKeyMode(void)
{
	pthread_mutex_lock(&g_hotKeyModeLock);
	OptionBits mode = g_hotKeyModeTop == NULL ? kHIHotKeyModeAllEnabled : g_hotKeyModeTop->mode;
	pthread_mutex_unlock(&g_hotKeyModeLock);
	return mode;
}
