// CFLAGS: -framework Foundation -framework QuickLookThumbnailing -framework UniformTypeIdentifiers
// Copyright (C) 2026 Darling developers
//
// What a QLThumbnailGenerationRequest stores, the constants of QuickLookThumbnailing, and handlers that are nil.
// quicklook_thumbnails.m has the thumbnails. Prints OK, or the failures with a non-zero exit status.

#import <Foundation/Foundation.h>
#import <QuickLookThumbnailing/QuickLookThumbnailing.h>
#import <UniformTypeIdentifiers/UTCoreTypes.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int failures;

#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); failures++; } } while (0)

typedef QLThumbnailGenerationRequestRepresentationTypes Types;

static QLThumbnailGenerationRequest *makeRequest(NSString *path, Types types)
{
	return [[QLThumbnailGenerationRequest alloc] initWithFileAtURL:[NSURL fileURLWithPath:path]
	                                                          size:CGSizeMake(128, 64)
	                                                         scale:2.0
	                                           representationTypes:types];
}

int main(void)
{
	@autoreleasepool {
		CHECK([QLThumbnailGenerator class] != Nil, "QLThumbnailGenerator is missing");
		CHECK([QLThumbnailGenerationRequest class] != Nil, "QLThumbnailGenerationRequest is missing");
		CHECK([QLThumbnailRepresentation class] != Nil, "QLThumbnailRepresentation is missing");
		CHECK([QLThumbnailErrorDomain length] > 0, "QLThumbnailErrorDomain is empty");

		QLThumbnailGenerationRequest *request = makeRequest(@"/tmp/quicklookthumbnailing-placeholder.txt", QLThumbnailGenerationRequestRepresentationTypeAll);
		CHECK(request.size.width == 128 && request.size.height == 64, "request size not stored");
		CHECK(request.scale == 2.0, "request scale not stored");
		CHECK(request.representationTypes == QLThumbnailGenerationRequestRepresentationTypeAll, "request representationTypes not stored");
		CHECK(request.minimumDimension == 0, "minimumDimension default is not 0");
		CHECK(request.iconMode == NO, "iconMode default is not NO");
		request.minimumDimension = 16;
		request.iconMode = YES;
		CHECK(request.minimumDimension == 16, "minimumDimension setter");
		CHECK(request.iconMode == YES, "iconMode setter");

		// contentType is null_resettable: never nil, derived from the file extension while unset.
		CHECK(request.contentType != nil, "contentType is nil when unset");
		CHECK([request.contentType conformsToType:UTTypeText], "contentType of a .txt file is not derived from the extension");
		request.contentType = UTTypePNG;
		CHECK([request.contentType isEqual:UTTypePNG], "contentType setter");
		request.contentType = nil;
		CHECK(request.contentType != nil, "contentType is nil after reset");
		CHECK([request.contentType conformsToType:UTTypeText], "contentType is not re-derived after reset");
		QLThumbnailGenerationRequest *bare = makeRequest(@"/tmp/quicklookthumbnailing-placeholder", QLThumbnailGenerationRequestRepresentationTypeIcon);
		CHECK(bare.contentType != nil, "contentType is nil for a file without an extension");

		// The numeric values and the domain string are the ones macOS 26.7.3 reports (black-box
		// observation); the enums are ABI, so a different number would change what callers compare.
		CHECK(QLThumbnailErrorGenerationFailed == 0, "QLThumbnailErrorGenerationFailed is not 0");
		CHECK(QLThumbnailErrorSavingToURLFailed == 1, "QLThumbnailErrorSavingToURLFailed is not 1");
		CHECK(QLThumbnailErrorNoCachedThumbnail == 2, "QLThumbnailErrorNoCachedThumbnail is not 2");
		CHECK(QLThumbnailErrorNoCloudThumbnail == 3, "QLThumbnailErrorNoCloudThumbnail is not 3");
		CHECK(QLThumbnailErrorRequestInvalid == 4, "QLThumbnailErrorRequestInvalid is not 4");
		CHECK(QLThumbnailErrorRequestCancelled == 5, "QLThumbnailErrorRequestCancelled is not 5");
		CHECK(QLThumbnailRepresentationTypeIcon == 0 && QLThumbnailRepresentationTypeLowQualityThumbnail == 1 &&
		      QLThumbnailRepresentationTypeThumbnail == 2, "QLThumbnailRepresentationType values are not 0, 1, 2");
		CHECK(QLThumbnailGenerationRequestRepresentationTypeIcon == 1 &&
		      QLThumbnailGenerationRequestRepresentationTypeLowQualityThumbnail == 2 &&
		      QLThumbnailGenerationRequestRepresentationTypeThumbnail == 4 &&
		      QLThumbnailGenerationRequestRepresentationTypeAll == 7, "request representation types are not 1, 2, 4, 7");
		CHECK([QLThumbnailErrorDomain isEqualToString:@"QLThumbnailErrorDomain"], "QLThumbnailErrorDomain string");

		QLThumbnailGenerator *generator = [QLThumbnailGenerator sharedGenerator];
		CHECK(generator != nil, "sharedGenerator is nil");
		CHECK(generator == [QLThumbnailGenerator sharedGenerator], "sharedGenerator is not a singleton");

		// Handlers that are nil must be accepted (updateHandler is documented as optional).
		void (^noBest)(QLThumbnailRepresentation *, NSError *) = NULL;
		void (^noSave)(NSError *) = NULL;
		[generator generateRepresentationsForRequest:request updateHandler:nil];
		[generator generateBestRepresentationForRequest:request completionHandler:noBest];
		[generator saveBestRepresentationForRequest:request toFileAtURL:[NSURL fileURLWithPath:@"/tmp/x.png"] withContentType:@"public.png" completionHandler:noSave];
		[generator saveBestRepresentationForRequest:request toFileAtURL:[NSURL fileURLWithPath:@"/tmp/x.png"] asContentType:UTTypePNG completionHandler:noSave];

		[generator cancelRequest:request];
		[generator cancelRequest:request];

		[request release];
		[bare release];
	}
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("OK\n");
	return 0;
}
