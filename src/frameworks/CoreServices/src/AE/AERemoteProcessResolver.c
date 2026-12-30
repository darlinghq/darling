/* Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <AE/AppleEvents.h>
#include <CarbonCore/MixedModeCallable.h>
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>

struct AERemoteProcessResolver {
	CFAllocatorRef allocator;
	pthread_mutex_t lock;
	unsigned owners;
	CFRunLoopSourceRef source;
};

typedef struct ResolverCompletion {
	AERemoteProcessResolverRef resolver;
	AERemoteProcessResolverCallback callback;
	void *info;
	CFAllocatorReleaseCallBack release;
} ResolverCompletion;

static void releaseResolver(AERemoteProcessResolverRef ref)
{
	pthread_mutex_lock(&ref->lock);
	Boolean last = --ref->owners == 0;
	pthread_mutex_unlock(&ref->lock);
	if (last) {
		CFAllocatorRef allocator = ref->allocator;
		pthread_mutex_destroy(&ref->lock);
		CFAllocatorDeallocate(allocator, ref);
		CFRelease(allocator);
	}
}

static void releaseCompletion(const void* ptr)
{
	const ResolverCompletion* completion = ptr;
	if (completion->release)
		_MixedModeCallableProc(completion->release)(completion->info);
	releaseResolver(completion->resolver);
	free((void*) completion);
}

static void performCompletion(void* ptr)
{
	ResolverCompletion* completion = ptr;
	_MixedModeCallableProc(completion->callback)(completion->resolver, completion->info);
}

AERemoteProcessResolverRef AECreateRemoteProcessResolver(CFAllocatorRef allocator, CFURLRef url)
{
	if (url == NULL || CFGetTypeID(url) != CFURLGetTypeID())
		return NULL;
	if (allocator == NULL)
		allocator = CFAllocatorGetDefault();
	AERemoteProcessResolverRef ref = CFAllocatorAllocate(allocator, sizeof(*ref), 0);
	if (ref == NULL)
		return NULL;
	if (pthread_mutex_init(&ref->lock, NULL) != 0) {
		CFAllocatorDeallocate(allocator, ref);
		return NULL;
	}
	ref->allocator = (CFAllocatorRef) CFRetain(allocator);
	ref->owners = 1;
	ref->source = NULL;
	return ref;
}

static void cancelSource(CFRunLoopSourceRef source)
{
	if (source) {
		CFRunLoopSourceInvalidate(source);
		CFRelease(source);
	}
}

void AEDisposeRemoteProcessResolver(AERemoteProcessResolverRef ref)
{
	if (ref == NULL)
		return;
	pthread_mutex_lock(&ref->lock);
	CFRunLoopSourceRef source = ref->source;
	ref->source = NULL;
	pthread_mutex_unlock(&ref->lock);
	cancelSource(source);
	releaseResolver(ref);
}

CFArrayRef AERemoteProcessResolverGetProcesses(AERemoteProcessResolverRef ref, CFStreamError* outError)
{
	// Remote Apple Events discovery is unavailable in Darling.
	// GUESS: Report the unsupported transport in the POSIX stream-error domain.
	if (outError) {
		outError->domain = kCFStreamErrorDomainPOSIX;
		outError->error = ref ? ENOTSUP : EINVAL;
	}
	return NULL;
}

void AERemoteProcessResolverScheduleWithRunLoop(AERemoteProcessResolverRef ref, CFRunLoopRef runLoop,
	CFStringRef runLoopMode, AERemoteProcessResolverCallback callback, const AERemoteProcessResolverContext* ctx)
{
	if (ref == NULL || runLoop == NULL || runLoopMode == NULL || callback == NULL || (ctx && ctx->version != 0))
		return;

	ResolverCompletion* completion = calloc(1, sizeof(*completion));
	if (completion == NULL)
		return;
	completion->resolver = ref;
	completion->callback = callback;
	if (ctx) {
		completion->info = ctx->retain ? (void*) _MixedModeCallableProc(ctx->retain)(ctx->info) : ctx->info;
		completion->release = ctx->release;
	}
	pthread_mutex_lock(&ref->lock);
	++ref->owners;
	pthread_mutex_unlock(&ref->lock);

	CFRunLoopSourceContext context = {
		.info = completion,
		.release = releaseCompletion,
		.perform = performCompletion,
	};
	CFRunLoopSourceRef source = CFRunLoopSourceCreate(ref->allocator, 0, &context);
	if (source == NULL) {
		releaseCompletion(completion);
		return;
	}

	pthread_mutex_lock(&ref->lock);
	CFRunLoopSourceRef previous = ref->source;
	ref->source = source;
	CFRetain(source);
	pthread_mutex_unlock(&ref->lock);
	cancelSource(previous);
	CFRunLoopAddSource(runLoop, source, runLoopMode);
	CFRunLoopSourceSignal(source);
	CFRunLoopWakeUp(runLoop);
	CFRelease(source);
}
