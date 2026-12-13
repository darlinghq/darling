/* Copyright (C) 2026 Lubos Dolezel */
#import <Foundation/NSArray.h>
#import <Foundation/NSError.h>
#import <Foundation/NSException.h>
#import <Foundation/NSObject.h>
#import <Foundation/NSString.h>
#import <Foundation/NSURL.h>
#include <dlfcn.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

@interface NSObject (DIAttachParamsFixture)
- (instancetype)initWithURL:(NSURL *)url error:(NSError **)error;
- (instancetype)initWithURL:(NSURL *)url shadowURLs:(NSArray<NSURL *> *)shadows error:(NSError **)error;
- (BOOL)autoMount;
- (BOOL)onDiskCache;
- (void)setOnDiskCache:(BOOL)enabled;
- (uint64_t)readPassphraseFlags;
- (void)setReadPassphraseFlags:(uint64_t)flags;
- (int64_t)fileMode;
- (void)setFileMode:(int64_t)mode;
+ (BOOL)attachWithParams:(NSObject *)params handle:(NSObject **)handle error:(NSError **)error;
@end

static BOOL checkError(NSError *error, NSInteger code)
{
	return [error.domain isEqualToString:NSPOSIXErrorDomain] && error.code == code;
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		if (argc < 2 || argc > 3)
			return 2;
		if (!dlopen("/System/Library/PrivateFrameworks/DiskImages2.framework/Versions/A/DiskImages2", RTLD_LAZY))
			return 3;

		Class type = NSClassFromString(@"DIAttachParams");
		if (![type instancesRespondToSelector:@selector(initWithURL:shadowURLs:error:)])
			return 4;

		NSURL *source = [NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[1]]];
		NSURL *directory = [source URLByDeletingLastPathComponent];
		NSURL *shadow = [directory URLByAppendingPathComponent:@"darling-test-unused.shadow"];
		NSURL *missing = [directory URLByAppendingPathComponent:@"darling-test-missing-source.dmg"];
		NSURL *remote = [NSURL URLWithString:@"https://fixture.invalid/test.shadow"];
		NSError *error = nil;
		NSObject *params = [[type alloc] initWithURL:source error:&error];
		if (!params || ![params autoMount] || error)
			return 5;

		params = [[type alloc] initWithURL:source shadowURLs:nil error:&error];
		if (!params || ![params autoMount] || error)
			return 6;
		params = [[type alloc] initWithURL:source shadowURLs:@[] error:&error];
		if (!params || ![params autoMount] || error)
			return 7;
		if ([params onDiskCache])
			return 14;
		[params setOnDiskCache:YES];
		if (![params onDiskCache])
			return 15;
		[params setOnDiskCache:NO];
		if ([params onDiskCache])
			return 16;

		if ([params readPassphraseFlags] != 7)
			return 17;
		uint64_t flags = UINT64_C(0x100000001);
		[params setReadPassphraseFlags:flags];
		if ([params readPassphraseFlags] != flags)
			return 18;

		if ([params fileMode] != 1)
			return 19;
		[params setFileMode:2];
		if ([params fileMode] != 2)
			return 20;

		params = [[type alloc] initWithURL:source shadowURLs:@[shadow] error:&error];
		if (!params || ![params autoMount] || error)
			return 8;

		if (argc == 3 && strcmp(argv[2], "--darling") == 0) {
			NSObject *handle = nil;
			Class framework = NSClassFromString(@"DiskImages2");
			if ([framework attachWithParams:params handle:&handle error:&error] || handle || !checkError(error, ENOTSUP))
				return 9;
		}

		error = nil;
		params = [[type alloc] initWithURL:source shadowURLs:@[remote] error:&error];
		if (params || !checkError(error, EINVAL))
			return 10;
		error = nil;
		params = [[type alloc] initWithURL:missing shadowURLs:@[] error:&error];
		if (params || !checkError(error, ENOENT))
			return 11;

		@try {
			(void)[[type alloc] initWithURL:nil shadowURLs:@[] error:NULL];
			return 12;
		} @catch (NSException *exception) {
			if (![exception.name isEqualToString:NSInvalidArgumentException])
				return 13;
		}

		puts("PASS DiskImages2 attach parameters with shadow URLs");
		return 0;
	}
}
