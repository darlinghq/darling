// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel

#ifndef DARLING_STUB_COMPLETION_H
#define DARLING_STUB_COMPLETION_H

#import <Foundation/Foundation.h>
#include <ctype.h>
#include <dispatch/dispatch.h>
#include <string.h>

extern void *_Block_copy(const void *block);
extern void _Block_release(const void *block);
extern const char *_Block_signature(void *block);

// The place, counted from 1, of the NSError argument in the signature of a block, or 0. The signature is the
// return type and the size, then the block itself and each argument, each type followed by its offset.
static inline int DarlingStubErrorArgument(const char *types)
{
	int offsets = 0, depth = 0;
	for (const char *p = types; p && *p; ) {
		if (*p == '"') {
			if (depth == 0 && !strncmp(p, "\"NSError\"", 9)) return offsets - 1;
			const char *end = strchr(p + 1, '"');
			if (!end) break;
			p = end + 1;
			continue;
		}
		if (*p == '{' || *p == '(' || *p == '[' || *p == '<') depth++;
		if (*p == '}' || *p == ')' || *p == ']' || *p == '>') depth--;
		if (depth == 0 && isdigit((unsigned char)*p)) {
			offsets++;
			while (isdigit((unsigned char)*p)) p++;
			continue;
		}
		p++;
	}
	return 0;
}

// Ends an operation that is not implemented: calls its completion block later, on a global queue. The signature of
// the block is not known to the caller of this function, so it is read from the block: an NSError argument gets an
// error, every other argument is nil, NO or 0. Anything that is not a block is ignored.
static inline void DarlingStubFailCompletion(id completion)
{
	if (![completion isKindOfClass:NSClassFromString(@"NSBlock")]) return;
	void *block = _Block_copy((__bridge const void *)completion);
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
		NSError *error = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFeatureUnsupportedError userInfo:nil];
		int place = DarlingStubErrorArgument(_Block_signature(block));
		void *arguments[6] = { 0 };
		if (place >= 1 && place <= 6) arguments[place - 1] = (__bridge void *)error;
		((void (^)(void *, void *, void *, void *, void *, void *))(__bridge id)block)(
			arguments[0], arguments[1], arguments[2], arguments[3], arguments[4], arguments[5]);
		_Block_release(block);
	});
}

#endif
