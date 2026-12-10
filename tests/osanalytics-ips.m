// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#import "../src/private-frameworks/OSAnalytics/include/OSAnalytics/OSAnalytics.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
		exit(1); \
	} \
} while (0)

static NSDictionary *Transform(NSString *directory, NSString *name, NSString *document, NSDictionary *options)
{
	NSURL *url = [NSURL fileURLWithPath:[directory stringByAppendingPathComponent:name]];
	if (document)
		CHECK([document writeToURL:url atomically:NO encoding:NSUTF8StringEncoding error:NULL]);
	return [OSALegacyXform transformURL:url options:options];
}

static void CheckError(NSDictionary *result, NSString *domain, NSInteger code)
{
	NSError *error = result[OSATransformResultError];
	CHECK([error isKindOfClass:[NSError class]]);
	CHECK([error.domain isEqualToString:domain]);
	CHECK(error.code == code);
}

static void CheckContains(NSString *text, NSString *part)
{
	if ([text rangeOfString:part].location == NSNotFound || !text) {
		fprintf(stderr, "Missing %s in report:\n%s\n", part.UTF8String, text.UTF8String ?: "(nil)");
		exit(1);
	}
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		CHECK(argc == 2);
		NSString *directory = [NSString stringWithUTF8String:argv[1]];
		CHECK([OSATransformResultReport isEqualToString:@"symbolicated_log"]);
		CHECK([OSATransformResultError isEqualToString:@"xform-error"]);
		CHECK([OSATransformOptionSymbolicate isEqualToString:@"xform-trace"]);

		CheckError(Transform(directory, @"missing.ips", nil, nil), @"OSALog", 1);
		CheckError(Transform(directory, @"empty.ips", @"", nil), NSCocoaErrorDomain, NSPropertyListReadCorruptError);
		CheckError(Transform(directory, @"invalid.ips", @"invalid\n{}", nil), NSCocoaErrorDomain, NSPropertyListReadCorruptError);
		CheckError(Transform(directory, @"array.ips", @"{\"bug_type\":\"309\"}\n[]", nil), NSCocoaErrorDomain, NSPropertyListReadCorruptError);
		CheckError(Transform(directory, @"unsupported.ips", @"{\"bug_type\":\"777\"}\n{}", nil), @"OSALegacyXform", 6);

		NSString *document = @"{\"bug_type\":\"309\",\"name\":\"DarlingProbe\"}\r\n"
			"{\n\"procName\":\"DarlingProbe\",\"procPath\":\"/example/DarlingProbe\",\"pid\":123,"
			"\"incident\":\"00000000-0000-0000-0000-000000000001\","
			"\"osVersion\":{\"train\":\"macOS 26.0\",\"build\":\"25A100\"},"
			"\"exception\":{\"type\":\"EXC_CRASH\",\"signal\":\"SIGABRT\"},\"faultingThread\":0,"
			"\"threads\":[{\"triggered\":true,\"frames\":[{\"imageIndex\":0,\"imageOffset\":16,"
			"\"symbol\":\"probe_main\",\"symbolLocation\":0},{\"imageIndex\":0,\"imageOffset\":32}]}],"
			"\"usedImages\":[{\"base\":4096,\"size\":256,\"name\":\"DarlingProbe\","
			"\"uuid\":\"00000000-0000-0000-0000-000000000002\",\"path\":\"/example/DarlingProbe\"}]}";
		NSDictionary *result = Transform(directory, @"documented.ips", document, nil);
		CHECK(!result[OSATransformResultError]);
		NSString *report = result[OSATransformResultReport];
		CheckContains(report, @"DarlingProbe [123]");
		CheckContains(report, @"macOS 26.0 (25A100)");
		CheckContains(report, @"EXC_CRASH (SIGABRT)");
		CheckContains(report, @"Thread 0 Crashed:");
		CheckContains(report, @"0x1010 probe_main + 0");
		CheckContains(report, @"0x1020 0x1000 + 32");
		CheckContains(report, @"0x10ff DarlingProbe");

		result = Transform(directory, @"documented.ips", nil, @{OSATransformOptionSymbolicate: @YES});
		CheckError(result, NSCocoaErrorDomain, NSFeatureUnsupportedError);
		CHECK([result[OSATransformResultReport] isEqualToString:report]);
		puts("PASS: OSAnalytics IPS transformation");
	}
	return 0;
}
