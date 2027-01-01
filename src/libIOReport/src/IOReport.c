#include <CoreFoundation/CoreFoundation.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct IOReportSubscriptionRef* IOReportSubscriptionRef;
typedef CFDictionaryRef IOReportSampleRef;

CFMutableDictionaryRef IOReportCopyChannelsInGroup(CFStringRef group, CFStringRef subgroup, uint64_t a, uint64_t b, uint64_t c) {
	return NULL;
}

/* Honest Linux N/A empty-channel stub: no IOReport kernel channels exist. */
CFMutableDictionaryRef IOReportCopyChannelsInCategories(uint32_t categories, uint64_t a, uint64_t b) {
	return NULL;
}

CFMutableDictionaryRef IOReportCopyAllChannels(uint64_t a, uint64_t b) {
	return NULL;
}

int IOReportGetChannelCount(CFMutableDictionaryRef dict) {
	return 0;
}

IOReportSubscriptionRef IOReportCreateSubscription(void* a, CFMutableDictionaryRef desiredChannels, CFMutableDictionaryRef* subbedChannels, uint64_t channel_id, CFTypeRef b) {
	if (subbedChannels) *subbedChannels = NULL;
	return NULL;
}

CFDictionaryRef IOReportCreateSamples(IOReportSubscriptionRef iorsub, CFMutableDictionaryRef subbedChannels, CFTypeRef a) {
	return NULL;
}

CFDictionaryRef IOReportCreateSamplesDelta(CFDictionaryRef prev, CFDictionaryRef current, CFTypeRef a) {
	return NULL;
}

int IOReportMergeChannels(CFMutableDictionaryRef a, CFDictionaryRef b, CFTypeRef c) {
	return 0;
}

typedef int (^ioreportiterateblock)(IOReportSampleRef ch);

void IOReportIterate(CFDictionaryRef samples, ioreportiterateblock block) {
}

int IOReportChannelGetFormat(CFDictionaryRef samples) {
	return 0;
}

long IOReportSimpleGetIntegerValue(CFDictionaryRef ch, int a) {
	return 0;
}

CFStringRef IOReportChannelGetDriverName(CFDictionaryRef ch) {
	return CFSTR("");
}

/* Presence stub: the return width and the meaning of 0 are guesses. There are no IOReport channels here. */
uint64_t IOReportChannelGetChannelID(CFDictionaryRef ch) {
	return 0;
}

CFStringRef IOReportChannelGetChannelName(CFDictionaryRef ch) {
	return CFSTR("");
}

CFStringRef IOReportChannelGetGroup(CFDictionaryRef ch) {
	return CFSTR("");
}

CFStringRef IOReportChannelGetSubGroup(CFDictionaryRef ch) {
	return CFSTR("");
}

CFStringRef IOReportChannelGetUnitLabel(CFDictionaryRef ch) {
	return CFSTR("");
}

int IOReportStateGetCount(CFDictionaryRef ch) {
	return 0;
}

uint64_t IOReportStateGetResidency(CFDictionaryRef ch, int index) {
	return 0;
}

CFStringRef IOReportStateGetNameForIndex(CFDictionaryRef ch, int index) {
	return CFSTR("");
}

int IOReportHistogramGetBucketCount(CFDictionaryRef ch) {
	return 0;
}

int IOReportHistogramGetBucketBounds(CFDictionaryRef ch, int index, uint64_t* lower, uint64_t* upper) {
	return 0;
}

uint64_t IOReportHistogramGetBucketHits(CFDictionaryRef ch, int index) {
	return 0;
}

long IOReportArrayGetValueAtIndex(CFDictionaryRef ch, int index) {
	return 0;
}

/* Fail-loud placeholder: signature and behavior are not publicly documented. */
void IOReportCopyChannelsForDrivers(void) {
	fprintf(stderr, "Darling: unimplemented private function IOReportCopyChannelsForDrivers\n");
	fflush(stderr);
	abort();
}
