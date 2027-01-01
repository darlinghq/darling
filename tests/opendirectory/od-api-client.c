// Copyright (C) 2026 Darling developers
//
// Host test of the opendirectoryd api client call (od_api_client.c) over the real schema codec, with a
// fake transport instead of XPC. Pinned behavior: success, the daemon's error text at the index the
// caller names, no reply data, a connection error, a bounded wait that reports an unknown outcome, and a
// reply that arrives after the timeout (also racing it) without touching freed memory.
#include <stdlib.h>
#include <alloca.h>
#include <Block.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <opendirectory/odutils.h>

#include "od_api_client.h"

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

typedef enum { CONNECTION_ERROR, REPLY_NOW, REPLY_LATER, NEVER } mode_t_;

static mode_t_ mode;
static CFDataRef scripted;      // data of the scripted reply
static uint64_t scriptedCode;
static int sends;
static odapi_reply_t stored;
static useconds_t lateDelay;
static CFDataRef lastRequest;

static int cancels, abandons;

// What XPC does with reply bytes: they are valid only while the handler runs, so they are poisoned and
// freed right after it returns. A reply that keeps a reference instead of copying reads freed memory.
static void replyWithTransientBytes(odapi_reply_t reply, CFDataRef source, uint64_t code)
{
	if (source == NULL)
	{
		reply(NULL, code, false);
		return;
	}
	CFIndex length = CFDataGetLength(source);
	UInt8* bytes = malloc((size_t) length);
	memcpy(bytes, CFDataGetBytePtr(source), (size_t) length);
	CFDataRef view = CFDataCreateWithBytesNoCopy(NULL, bytes, length, kCFAllocatorNull);
	reply(view, code, false);
	CFRelease(view);
	memset(bytes, 0xA5, (size_t) length);
	free(bytes);
}

static odapi_cancel_t fake(CFDataRef request, odapi_reply_t reply)
{
	sends++;
	CHECK(CFDataGetLength(request) > 0);
	if (lastRequest != NULL)
		CFRelease(lastRequest);
	lastRequest = CFDataCreateCopy(NULL, request);
	switch (mode)
	{
		case CONNECTION_ERROR:
			reply(NULL, 0, true);
			break;
		case REPLY_NOW:
			replyWithTransientBytes(reply, scripted, scriptedCode);
			break;
		case REPLY_LATER:
		{
			// From another thread after a delay, with its own copy of the block as XPC would hold.
			odapi_reply_t copy = Block_copy(reply);
			CFDataRef data = scripted != NULL ? CFRetain(scripted) : NULL;
			uint64_t code = scriptedCode;
			useconds_t delay = lateDelay;
			dispatch_async(dispatch_get_global_queue(0, 0), ^{
				usleep(delay);
				replyWithTransientBytes(copy, data, code);
				if (data != NULL)
					CFRelease(data);
				Block_release(copy);
			});
			break;
		}
		case NEVER:
			stored = Block_copy(reply);
			break;
	}
	// The transport's own handle on the connection: told once whether the caller gave up.
	return Block_copy(^(bool abandon) {
		cancels++;
		if (abandon)
			abandons++;
	});
}

static CFDataRef encoded(CFDictionaryRef plist)
{
	CFDataRef data = CFPropertyListCreateData(NULL, plist, kCFPropertyListBinaryFormat_v1_0, 0, NULL);
	CFRelease(plist);
	return data;
}

static void script(CFDataRef data, uint64_t code)
{
	if (scripted != NULL)
		CFRelease(scripted);
	scripted = data;
	scriptedCode = code;
}

static bool is(CFStringRef s, const char* expected)
{
	CFStringRef e = CFStringCreateWithCString(NULL, expected, kCFStringEncodingUTF8);
	bool same = s != NULL && CFEqual(s, e);
	CFRelease(e);
	return same;
}

static void done(odapi_outcome_t* o)
{
	if (o->result != NULL)
		CFRelease(o->result);
	if (o->text != NULL)
		CFRelease(o->text);
}

static CFDictionaryRef request(void)
{
	return schema_construct_request(CFSTR("ODRecordDelete"), 2, CFSTR("dsRecTypeStandard:Users"), CFSTR("ann"));
}

// What the last request said: its function and the text of parameter i.
static bool sent(const char* function, CFIndex nparams)
{
	CFStringRef fn = NULL;
	CFArrayRef params = NULL;
	bool ok = lastRequest != NULL && schema_deconstruct_request(lastRequest, &fn, &params) == SCHEMA_OK && is(fn, function) && CFArrayGetCount(params) == nparams;
	if (fn != NULL)
		CFRelease(fn);
	if (params != NULL)
		CFRelease(params);
	return ok;
}

static CFArrayRef sentParams(void)
{
	CFStringRef fn = NULL;
	CFArrayRef params = NULL;
	schema_deconstruct_request(lastRequest, &fn, &params);
	if (fn != NULL)
		CFRelease(fn);
	return params;
}

static void testChange(void)
{
	odapi_outcome_t o;
	CFStringRef type = CFSTR("dsRecTypeStandard:Users"), attr = CFSTR("dsAttrTypeStandard:RealName");
	CFStringRef names[2] = { CFSTR("Ann"), CFSTR("Ann B") };
	CFArrayRef two = CFArrayCreate(NULL, (const void**) names, 2, &kCFTypeArrayCallBacks);
	CFArrayRef none = CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt32Type, &(SInt32){7});
	CFArrayRef withNumber = CFArrayCreate(NULL, (const void*[]){number}, 1, &kCFTypeArrayCallBacks);

	mode = REPLY_NOW;
	script(encoded(schema_construct_result(CFSTR("ODRecordSetValue"), 2, NULL, NULL)), 0);

	// each operation names its function and sends the type, name, attribute and values in that order
	sends = 0;
	odapi_change(fake, ODAPI_TIMEOUT_NS, ODAPI_SET, type, CFSTR("ann"), attr, two, &o);
	CHECK(o.code == 0 && sends == 1 && sent("ODRecordSetValue", 4));
	CFArrayRef p = sentParams();
	CHECK(is(CFArrayGetValueAtIndex(p, 0), "dsRecTypeStandard:Users") && is(CFArrayGetValueAtIndex(p, 1), "ann") && is(CFArrayGetValueAtIndex(p, 2), "dsAttrTypeStandard:RealName"));
	CHECK(CFEqual(CFArrayGetValueAtIndex(p, 3), two));
	CFRelease(p);
	done(&o);
	odapi_change(fake, ODAPI_TIMEOUT_NS, ODAPI_SET, type, CFSTR("ann"), attr, none, &o);   // no values deletes the attribute
	CHECK(o.code == 0 && sent("ODRecordSetValue", 4));
	p = sentParams();
	CHECK(CFArrayGetCount(CFArrayGetValueAtIndex(p, 3)) == 0);
	CFRelease(p);
	done(&o);
	odapi_change(fake, ODAPI_TIMEOUT_NS, ODAPI_ADD, type, CFSTR("ann"), attr, CFSTR("v"), &o);
	CHECK(o.code == 0 && sent("ODRecordAddValue", 4));
	p = sentParams();
	CHECK(is(CFArrayGetValueAtIndex(p, 3), "v"));
	CFRelease(p);
	done(&o);
	odapi_change(fake, ODAPI_TIMEOUT_NS, ODAPI_REMOVE, type, CFSTR("ann"), attr, CFSTR("v"), &o);
	CHECK(o.code == 0 && sent("ODRecordRemoveValue", 4));
	done(&o);

	// the wrong shape of value is a parameter error and nothing is sent
	sends = 0;
	odapi_change(fake, ODAPI_TIMEOUT_NS, ODAPI_SET, type, CFSTR("ann"), attr, CFSTR("v"), &o);
	CHECK(o.code == ODAPI_ERROR_PARAMETER && o.result == NULL && o.text != NULL);
	done(&o);
	odapi_change(fake, ODAPI_TIMEOUT_NS, ODAPI_ADD, type, CFSTR("ann"), attr, two, &o);
	CHECK(o.code == ODAPI_ERROR_PARAMETER);
	done(&o);
	odapi_change(fake, ODAPI_TIMEOUT_NS, ODAPI_SET, type, CFSTR("ann"), attr, withNumber, &o);
	CHECK(o.code == ODAPI_ERROR_PARAMETER);
	done(&o);
	odapi_change(fake, ODAPI_TIMEOUT_NS, ODAPI_REMOVE, type, CFSTR("ann"), attr, number, &o);
	CHECK(o.code == ODAPI_ERROR_PARAMETER);
	done(&o);
	odapi_change(fake, ODAPI_TIMEOUT_NS, ODAPI_ADD, type, CFSTR("ann"), attr, NULL, &o);
	CHECK(o.code == ODAPI_ERROR_PARAMETER);
	done(&o);
	{
		char* big = malloc(SCHEMA_MAX_STRING + 2);
		memset(big, 'a', SCHEMA_MAX_STRING + 1);
		big[SCHEMA_MAX_STRING + 1] = 0;
		CFStringRef over = CFStringCreateWithCString(NULL, big, kCFStringEncodingUTF8);
		odapi_change(fake, ODAPI_TIMEOUT_NS, ODAPI_ADD, type, CFSTR("ann"), attr, over, &o);   // the codec's limit
		CHECK(o.code == ODAPI_ERROR_PARAMETER);
		done(&o);
		CFRelease(over);
		free(big);
	}
	CHECK(sends == 0);

	// the daemon's text for these calls is at index 1
	script(encoded(schema_construct_result(CFSTR("ODRecordRemoveValue"), 2, NULL, CFSTR("value not there"))), 4203);
	odapi_change(fake, ODAPI_TIMEOUT_NS, ODAPI_REMOVE, type, CFSTR("ann"), attr, CFSTR("v"), &o);
	CHECK(o.code == 4203 && is(o.text, "value not there"));
	done(&o);

	CFRelease(withNumber); CFRelease(number); CFRelease(none); CFRelease(two);
}

static void testCopyAttributes(void)
{
	CFStringRef a[2] = { CFSTR("x"), CFSTR("y") };
	CFArrayRef values = CFArrayCreate(NULL, (const void**) a, 2, &kCFTypeArrayCallBacks);
	CFStringRef key = CFSTR("dsAttrTypeStandard:RecordName");
	CFDictionaryRef good = CFDictionaryCreate(NULL, (const void**) &key, (const void**) &values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);

	CFMutableDictionaryRef copy = odapi_copy_attributes(good);
	CHECK(copy != NULL && CFEqual(copy, good) && (CFTypeRef) copy != (CFTypeRef) good);
	if (copy != NULL)
		CFRelease(copy);
	CFDictionaryRef empty = CFDictionaryCreate(NULL, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	copy = odapi_copy_attributes(empty);
	CHECK(copy != NULL && CFDictionaryGetCount(copy) == 0);
	CFRelease(copy);

	CHECK(odapi_copy_attributes(NULL) == NULL);
	CHECK(odapi_copy_attributes(values) == NULL);           // not a dictionary
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt32Type, &(SInt32){7});
	CFDictionaryRef numberKey = CFDictionaryCreate(NULL, (const void**) &number, (const void**) &values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CHECK(odapi_copy_attributes(numberKey) == NULL);        // a key that is not a string
	CFDictionaryRef notArray = CFDictionaryCreate(NULL, (const void**) &key, (const void**) &number, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CHECK(odapi_copy_attributes(notArray) == NULL);         // a value that is not an array
	CFArrayRef mixed = CFArrayCreate(NULL, (const void*[]){CFSTR("x"), number}, 2, &kCFTypeArrayCallBacks);
	CFDictionaryRef badElement = CFDictionaryCreate(NULL, (const void**) &key, (const void**) &mixed, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CHECK(odapi_copy_attributes(badElement) == NULL);       // an element that is not a string

	CFRelease(badElement); CFRelease(mixed); CFRelease(notArray); CFRelease(numberKey); CFRelease(number);
	CFRelease(empty); CFRelease(good); CFRelease(values);
}

int main(void)
{
	odapi_outcome_t o;
	CFDictionaryRef req = request();

	// success: the decoded result is handed over, NULL is NULL
	mode = REPLY_NOW;
	script(encoded(schema_construct_result(CFSTR("ODRecordDelete"), 2, NULL, NULL)), 0);
	odapi_call(fake, ODAPI_TIMEOUT_NS, req, 1, &o);
	CHECK(o.code == 0 && o.text == NULL && o.result != NULL && CFArrayGetCount(o.result) == 2);
	CHECK(schema_get_value_at_index(o.result, 0) == NULL);
	done(&o);

	// the daemon's text is read at the index the caller names (0 for create, 1 for the others)
	script(encoded(schema_construct_result(CFSTR("ODNodeCreateRecord"), 1, CFSTR("already there"))), 4102);
	odapi_call(fake, ODAPI_TIMEOUT_NS, req, 0, &o);
	CHECK(o.code == 4102 && is(o.text, "already there"));
	done(&o);
	script(encoded(schema_construct_result(CFSTR("ODRecordDelete"), 2, NULL, CFSTR("not a directory record"))), 4104);
	odapi_call(fake, ODAPI_TIMEOUT_NS, req, 1, &o);
	CHECK(o.code == 4104 && is(o.text, "not a directory record"));
	done(&o);

	// an error text that is not a string (or missing) never reaches the caller as such
	CFNumberRef one = CFNumberCreate(NULL, kCFNumberSInt32Type, &(SInt32){1});
	script(encoded(schema_construct_result(CFSTR("ODRecordDelete"), 2, NULL, one)), 4104);
	odapi_call(fake, ODAPI_TIMEOUT_NS, req, 1, &o);
	CHECK(o.code == 4104 && o.text != NULL && CFGetTypeID(o.text) == CFStringGetTypeID() && !is(o.text, "1"));
	done(&o);
	CFRelease(one);
	script(encoded(schema_construct_result(CFSTR("ODRecordDelete"), 0)), 4104);
	odapi_call(fake, ODAPI_TIMEOUT_NS, req, 1, &o);
	CHECK(o.code == 4104 && o.text != NULL);
	done(&o);

	// no data with an error code keeps the code; no data with success, or unreadable data, is a daemon error
	script(NULL, 4001);
	odapi_call(fake, ODAPI_TIMEOUT_NS, req, 1, &o);
	CHECK(o.code == 4001 && o.result == NULL && o.text != NULL);
	done(&o);
	script(NULL, 0);
	odapi_call(fake, ODAPI_TIMEOUT_NS, req, 1, &o);
	CHECK(o.code == ODAPI_ERROR_DAEMON && o.result == NULL && o.text != NULL);
	done(&o);
	script(CFDataCreate(NULL, (const UInt8*) "junk", 4), 0);
	odapi_call(fake, ODAPI_TIMEOUT_NS, req, 1, &o);
	CHECK(o.code == ODAPI_ERROR_DAEMON && o.result == NULL);
	done(&o);

	// no service
	mode = CONNECTION_ERROR;
	odapi_call(fake, ODAPI_TIMEOUT_NS, req, 1, &o);
	CHECK(o.code == ODAPI_ERROR_DAEMON && o.result == NULL && is(o.text, "cannot reach opendirectoryd"));
	done(&o);

	// a request that cannot be encoded is not sent
	CFSetRef set = CFSetCreate(NULL, NULL, 0, &kCFTypeSetCallBacks);
	CFDictionaryRef bad = CFDictionaryCreate(NULL, (const void*[]){CFSTR("k")}, (const void*[]){set}, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	sends = 0;
	odapi_call(fake, ODAPI_TIMEOUT_NS, bad, 1, &o);
	CHECK(o.code == ODAPI_ERROR_DAEMON && sends == 0);
	done(&o);
	CFRelease(bad);
	CFRelease(set);

	// a reply in time releases the transport's handle without abandoning the connection
	mode = REPLY_NOW;
	cancels = abandons = 0;
	script(encoded(schema_construct_result(CFSTR("ODRecordDelete"), 2, NULL, NULL)), 0);
	odapi_call(fake, ODAPI_TIMEOUT_NS, req, 1, &o);
	CHECK(o.code == 0 && cancels == 1 && abandons == 0);
	done(&o);

	// no reply within the bound: unknown outcome, then the reply arrives late
	mode = NEVER;
	cancels = abandons = 0;
	odapi_call(fake, 50 * NSEC_PER_MSEC, req, 1, &o);
	CHECK(o.code == ODAPI_ERROR_TIMEOUT && o.result == NULL && o.text != NULL && CFStringFind(o.text, CFSTR("may have been applied"), 0).location != kCFNotFound);
	done(&o);
	CHECK(stored != NULL);
	CHECK(cancels == 1 && abandons == 1);   // the caller gave up: the transport is told to drop the connection
	script(encoded(schema_construct_result(CFSTR("ODRecordDelete"), 2, NULL, NULL)), 0);
	replyWithTransientBytes(stored, scripted, 0);   // would be a use after free with a stack context; ASAN checks
	Block_release(stored);

	// replies racing the timeout from both sides
	mode = REPLY_LATER;
	int timeouts = 0, replies = 0;
	for (int i = 0; i < 300; i++)
	{
		lateDelay = (useconds_t) (i % 40) * 100;
		odapi_call(fake, 2 * NSEC_PER_MSEC, req, 1, &o);
		if (o.code == ODAPI_ERROR_TIMEOUT)
			timeouts++;
		else if (o.code == 0 && o.result != NULL)
			replies++;
		else
			CHECK(0);
		done(&o);
	}
	CHECK(timeouts + replies == 300);
	usleep(50000);   // let the last late blocks finish before the leak check

	CFRelease(req);
	testChange();
	testCopyAttributes();
	script(NULL, 0);
	if (lastRequest != NULL)
		CFRelease(lastRequest);
	if (failures == 0)
		printf("PASS (%d replies, %d timeouts)\n", replies, timeouts);
	return failures != 0;
}
