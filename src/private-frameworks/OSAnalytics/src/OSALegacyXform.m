// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#import "../include/OSAnalytics/OSAnalytics.h"

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>

// IPS field definitions and the legacy report sections are documented in
// Apple's "Interpreting the JSON format of a crash report" and "Examining the
// fields in a crash report". Result keys were verified by calling the
// transformer with synthetic inputs on macOS 26.7.3.
NSString *const OSATransformOptionSymbolicate = @"xform-trace";
NSString *const OSATransformResultError = @"xform-error";
NSString *const OSATransformResultReport = @"symbolicated_log";

// Value read from the macOS 26.6.2 (25G83) shared cache by a program run in a Darling guest.
NSString *const kOSALogMetadataAppName = @"name";

static NSDictionary *DictionaryValue(id value)
{
	return [value isKindOfClass:[NSDictionary class]] ? value : nil;
}

static NSArray *ArrayValue(id value)
{
	return [value isKindOfClass:[NSArray class]] ? value : nil;
}

static NSString *StringValue(id value)
{
	if ([value isKindOfClass:[NSString class]])
		return value;
	if ([value isKindOfClass:[NSNumber class]])
		return [value stringValue];
	return nil;
}

static BOOL UnsignedValue(id value, uint64_t *result)
{
	if (![value isKindOfClass:[NSNumber class]])
		return NO;

	const char *number = [[value stringValue] UTF8String];
	if (!number || number[0] < '0' || number[0] > '9')
		return NO;

	char *end;
	errno = 0;
	unsigned long long converted = strtoull(number, &end, 10);
	if (errno == ERANGE || *end != '\0')
		return NO;

	*result = converted;
	return YES;
}

static NSDictionary *TransformError(NSString *domain, NSInteger code, NSString *message)
{
	NSError *error = [NSError errorWithDomain:domain code:code
		userInfo:@{NSLocalizedDescriptionKey: message}];
	return @{OSATransformResultError: error};
}

static NSDictionary *JSONError(NSError *error)
{
	NSString *detail = error.localizedDescription ?: @"The crash report does not contain a JSON object.";
	return TransformError(NSCocoaErrorDomain, NSPropertyListReadCorruptError,
		[NSString stringWithFormat:@"Unable to read JSON: %@", detail]);
}

static void AppendProcessDetails(NSMutableString *report, NSDictionary *header, NSDictionary *body)
{
	NSDictionary *bundle = DictionaryValue(body[@"bundleInfo"]);
	NSDictionary *os = DictionaryValue(body[@"osVersion"]);
	NSString *name = StringValue(body[@"procName"]) ?: StringValue(header[@"name"]) ?: @"???";
	NSString *identifier = StringValue(bundle[@"CFBundleIdentifier"]) ?: StringValue(header[@"bundleID"]) ?: name;
	NSString *incident = StringValue(body[@"incident"]) ?: StringValue(header[@"incident_id"]) ?: [[NSUUID UUID] UUIDString];
	NSString *version = StringValue(bundle[@"CFBundleShortVersionString"]);
	NSString *build = StringValue(bundle[@"CFBundleVersion"]) ?: StringValue(header[@"build_version"]);
	NSString *versionText = version && build ? [NSString stringWithFormat:@"%@ (%@)", version, build] : version ?: build ?: @"???";
	NSString *codeType = StringValue(body[@"cpuType"]) ?: @"";
	NSString *architecture = [body[@"translated"] isEqual:@YES] ? @"Translated" : @"Native";

	[report appendFormat:@"\nIncident Identifier: %@\nCrashReporter Key:   %@\nHardware Model:      %@\n",
		incident, StringValue(body[@"crashReporterKey"]) ?: @"", StringValue(body[@"modelCode"]) ?: @""];
	[report appendFormat:@"Process:             %@ [%@]\nPath:                %@\nIdentifier:          %@\nVersion:             %@\n",
		name, StringValue(body[@"pid"]) ?: @"", StringValue(body[@"procPath"]) ?: @"???", identifier, versionText];
	[report appendFormat:@"Code Type:           %@ (%@)\nRole:                %@\nParent Process:      %@ [%@]\nCoalition:           %@ [%@]\n\n",
		codeType, architecture, StringValue(body[@"procRole"]) ?: @"Unspecified",
		StringValue(body[@"parentProc"]) ?: @"???", StringValue(body[@"parentPid"]) ?: @"Unknown",
		StringValue(body[@"coalitionName"]) ?: @"<none>", StringValue(body[@"coalitionID"]) ?: @""];
	[report appendFormat:@"Date/Time:           %@\nLaunch Time:         %@\nOS Version:          %@ (%@)\nRelease Type:        %@\nReport Version:      104\n\n",
		StringValue(body[@"captureTime"]) ?: @"", StringValue(body[@"procLaunch"]) ?: @"",
		StringValue(os[@"train"]) ?: @"", StringValue(os[@"build"]) ?: @"", StringValue(os[@"releaseType"]) ?: @""];
}

static void AppendTermination(NSMutableString *report, NSDictionary *body, NSNumber *fault)
{
	NSDictionary *exception = DictionaryValue(body[@"exception"]);
	NSDictionary *termination = DictionaryValue(body[@"termination"]);
	NSString *type = StringValue(exception[@"type"]) ?: @"";
	NSString *signal = StringValue(exception[@"signal"]);
	if (signal.length)
		type = [type stringByAppendingFormat:@" (%@)", signal];
	[report appendFormat:@"Exception Type:  %@\n", type];
	if (StringValue(exception[@"subtype"]).length)
		[report appendFormat:@"Exception Subtype: %@\n", StringValue(exception[@"subtype"])];
	if (StringValue(exception[@"codes"]).length)
		[report appendFormat:@"Exception Codes: %@\n", StringValue(exception[@"codes"])];
	if (termination.count) {
		[report appendFormat:@"Termination Reason: Namespace %@, Code %@\n",
			StringValue(termination[@"namespace"]) ?: @"Unknown", StringValue(termination[@"code"]) ?: @"Unknown"];
	}
	[report appendFormat:@"Triggered by Thread:  %@\n\n", fault ?: @"Unknown"];
}

static void AppendFrames(NSMutableString *report, NSArray *frames, NSArray *images)
{
	NSUInteger index = 0;
	for (id entry in frames) {
		NSDictionary *frame = DictionaryValue(entry);
		uint64_t imageIndex, offset;
		NSDictionary *image = nil;
		if (UnsignedValue(frame[@"imageIndex"], &imageIndex) && imageIndex < images.count)
			image = DictionaryValue(images[(NSUInteger)imageIndex]);
		NSString *name = StringValue(image[@"name"]) ?: [StringValue(image[@"path"]) lastPathComponent] ?: @"???";

		uint64_t base = 0;
		UnsignedValue(image[@"base"], &base);
		BOOL hasAddress = UnsignedValue(frame[@"imageOffset"], &offset) && offset <= UINT64_MAX - base;
		NSString *address = hasAddress ? [NSString stringWithFormat:@"0x%llx", (unsigned long long)(base + offset)] : @"???";
		[report appendFormat:@"%-4lu%-31s\t%18s ", (unsigned long)index++, name.UTF8String, address.UTF8String];

		NSString *symbol = StringValue(frame[@"symbol"]);
		if (symbol.length) {
			[report appendString:symbol];
			if (StringValue(frame[@"symbolLocation"]))
				[report appendFormat:@" + %@", StringValue(frame[@"symbolLocation"])];
		} else if (hasAddress) {
			[report appendFormat:@"0x%llx + %llu", (unsigned long long)base, (unsigned long long)offset];
		} else {
			[report appendString:@"???"];
		}
		[report appendString:@"\n"];
	}
}

static void AppendThreads(NSMutableString *report, NSArray *threads, NSArray *images, NSNumber *fault)
{
	if (!threads.count) {
		[report appendString:@"Backtrace not available\n\n"];
		return;
	}

	NSUInteger index = 0;
	for (id entry in threads) {
		NSDictionary *thread = DictionaryValue(entry);
		BOOL crashed = [fault isEqualToNumber:@(index)];
		NSString *queue = StringValue(thread[@"queue"]);
		NSString *name = StringValue(thread[@"name"]);
		[report appendFormat:@"Thread %lu%@:", (unsigned long)index++, crashed ? @" Crashed" : @""];
		if (queue.length)
			[report appendFormat:@" Dispatch queue: %@", queue];
		else if (name.length)
			[report appendFormat:@" %@", name];
		[report appendString:@"\n"];
		AppendFrames(report, ArrayValue(thread[@"frames"]), images);
		[report appendString:@"\n"];
	}
}

static void AppendImages(NSMutableString *report, NSArray *images)
{
	[report appendString:@"\nBinary Images:\n"];
	if (!images.count) {
		[report appendString:@"Binary images description not available\n"];
		return;
	}

	for (id entry in images) {
		NSDictionary *image = DictionaryValue(entry);
		uint64_t base, size;
		if (!UnsignedValue(image[@"base"], &base) || !UnsignedValue(image[@"size"], &size)
			|| size == 0 || size - 1 > UINT64_MAX - base)
			continue;

		NSString *path = StringValue(image[@"path"]) ?: @"";
		NSString *name = StringValue(image[@"name"]) ?: path.lastPathComponent;
		NSString *uuid = [StringValue(image[@"uuid"]) uppercaseString] ?: @"";
		[report appendFormat:@"%18s - %18s %@ (*) <%@> %@\n",
			[[NSString stringWithFormat:@"0x%llx", (unsigned long long)base] UTF8String],
			[[NSString stringWithFormat:@"0x%llx", (unsigned long long)(base + size - 1)] UTF8String],
			name.length ? name : @"???", uuid, path];
	}
}

static NSString *LegacyReport(NSDictionary *header, NSDictionary *body)
{
	NSMutableString *report = [NSMutableString string];
	NSArray *images = ArrayValue(body[@"usedImages"]);
	NSArray *threads = ArrayValue(body[@"threads"]);
	uint64_t faultIndex;
	NSNumber *fault = UnsignedValue(body[@"faultingThread"], &faultIndex) ? @(faultIndex) : nil;

	AppendProcessDetails(report, header, body);
	AppendTermination(report, body, fault);

	NSArray *lastException = ArrayValue(body[@"lastExceptionBacktrace"]);
	if (lastException.count) {
		[report appendString:@"Last Exception Backtrace:\n"];
		AppendFrames(report, lastException, images);
		[report appendString:@"\n"];
	}

	AppendThreads(report, threads, images, fault);
	NSString *vmSummary = StringValue(body[@"vmSummary"]);
	if (vmSummary.length)
		[report appendFormat:@"\nVM Region Summary:\n%@\n", vmSummary];
	AppendImages(report, images);
	[report appendString:@"\nEOF\n\n"];
	return report;
}

@implementation OSALegacyXform

+ (NSDictionary *)transformURL:(NSURL *)url options:(NSDictionary *)options
{
	NSError *error = nil;
	NSData *input = url.isFileURL ? [NSData dataWithContentsOfURL:url options:NSDataReadingMappedIfSafe error:&error] : nil;
	if (!input) {
		return TransformError(@"OSALog", 1, [NSString stringWithFormat:@"Unable to load log '%@': %@",
			url ?: @"", error.localizedDescription ?: @"A local report file is required."]);
	}

	// Only the first line is metadata. The remaining object may be pretty
	// printed, and can contain complete stack and image tables.
	NSData *newline = [NSData dataWithBytes:"\n" length:1];
	NSRange separator = [input rangeOfData:newline options:0 range:NSMakeRange(0, input.length)];
	if (separator.location == NSNotFound)
		return JSONError(nil);

	NSDictionary *header = DictionaryValue([NSJSONSerialization JSONObjectWithData:
		[input subdataWithRange:NSMakeRange(0, separator.location)] options:0 error:&error]);
	if (!header)
		return JSONError(error);

	if (![StringValue(header[@"bug_type"]) isEqualToString:@"309"])
		return TransformError(@"OSALegacyXform", 6, @"legacy conversion not supported for log type");

	NSUInteger bodyStart = NSMaxRange(separator);
	NSDictionary *body = DictionaryValue([NSJSONSerialization JSONObjectWithData:
		[input subdataWithRange:NSMakeRange(bodyStart, input.length - bodyStart)] options:0 error:&error]);
	if (!body)
		return JSONError(error);

	NSString *report = LegacyReport(header, body);
	id symbolicate = options[OSATransformOptionSymbolicate];
	if ([symbolicate isKindOfClass:[NSNumber class]] && [symbolicate boolValue]) {
		// Preserve the useful conversion alongside the unresolved request.
		NSError *unsupported = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFeatureUnsupportedError
			userInfo:@{NSLocalizedDescriptionKey: @"Resolving additional crash report symbols is unavailable."}];
		return @{OSATransformResultReport: report, OSATransformResultError: unsupported};
	}
	return @{OSATransformResultReport: report};
}

@end
