// Clean-room regression test for LinkPresentation class/metaclass exports,
// inheritance chains, protocol conformance, and copy/secure-coding hooks.
// 64-bit only (LinkPresentation sets DARLING_LIB_64BIT_ONLY TRUE).
// CFLAGS: -framework Foundation -fno-objc-arc
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int conforms_along_chain(Class cls, Protocol *proto)
{
	Class cur = cls;
	int depth = 0;
	while (cur != Nil && depth < 32) {
		if (class_conformsToProtocol(cur, proto))
			return 1;
		cur = class_getSuperclass(cur);
		depth++;
	}
	return 0;
}

static void check_class(void *handle, const char *cls_name, const char *super_name, int secure_coding, int copying)
{
	Class cls = objc_getClass(cls_name);
	CHECK(cls != Nil);
#ifdef __LP64__
	if (handle && cls != Nil) {
		char sym[160];
		snprintf(sym, sizeof(sym), "OBJC_CLASS_$_%s", cls_name);
		void *cs = dlsym(handle, sym);
		CHECK(cs != NULL && (Class)cs == cls);
		snprintf(sym, sizeof(sym), "OBJC_METACLASS_$_%s", cls_name);
		void *ms = dlsym(handle, sym);
		CHECK(ms != NULL && (Class)ms == object_getClass(cls));
	}
#else
	(void)handle;
#endif
	if (cls == Nil)
		return;
	const char *img = class_getImageName(cls);
	CHECK(img != NULL && strstr(img, "LinkPresentation.framework/Versions/A/LinkPresentation") != NULL);
	Class sup = class_getSuperclass(cls);
	CHECK(sup != Nil && strcmp(class_getName(sup), super_name) == 0);
	CHECK(conforms_along_chain(cls, @protocol(NSSecureCoding)) == secure_coding);
	CHECK(conforms_along_chain(cls, @protocol(NSCopying)) == copying);
	if (secure_coding) {
		CHECK([cls respondsToSelector:@selector(supportsSecureCoding)]);
		if ([cls respondsToSelector:@selector(supportsSecureCoding)])
			CHECK([cls supportsSecureCoding] == YES);
		CHECK([cls instancesRespondToSelector:@selector(encodeWithCoder:)]);
		CHECK([cls instancesRespondToSelector:@selector(initWithCoder:)]);
		id decoded = [[cls alloc] initWithCoder:nil];
		CHECK(decoded == nil);
		[decoded release];
	}
	if (copying) {
		id inst = [[cls alloc] init];
		id copy = [inst copy];
		CHECK(inst != nil && copy != nil && copy != inst && [copy isMemberOfClass:cls]);
		[copy release];
		[inst release];
	}
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	void *handle = dlopen("/System/Library/Frameworks/LinkPresentation.framework/Versions/A/LinkPresentation", RTLD_NOW);
	if (!handle)
		fprintf(stderr, "dlopen failed: %s\n", dlerror());
	CHECK(handle != NULL);

	static const struct {
		const char *name;
		const char *super_name;
		int secure_coding;
		int copying;
	} k_classes[] = {
		{ "LPSpecializationMetadata", "NSObject", 1, 1 },
		{ "LPAppStoreStoryMetadata", "LPSpecializationMetadata", 1, 1 },
		{ "LPFileMetadata", "LPSpecializationMetadata", 1, 1 },
		{ "LPMapCollectionMetadata", "LPSpecializationMetadata", 1, 1 },
		{ "LPMapCollectionPublisherMetadata", "LPSpecializationMetadata", 1, 1 },
		{ "LPiTunesMediaAudioBookMetadata", "LPSpecializationMetadata", 1, 1 },
		{ "LPiTunesMediaBookMetadata", "LPSpecializationMetadata", 1, 1 },
		{ "LPiTunesMediaPodcastEpisodeMetadata", "LPSpecializationMetadata", 1, 1 },
		{ "LPiTunesMediaPodcastMetadata", "LPSpecializationMetadata", 1, 1 },
		{ "LPImage", "NSObject", 1, 0 },
		{ "LPImageProperties", "NSObject", 0, 1 },
		{ "LPLinkMetadataPresentationTransformer", "NSObject", 0, 0 },
		{ "LPLinkRendererSizeClassParameters", "NSObject", 1, 0 },
		{ "LPLinkSnapshotConfiguration", "NSObject", 1, 0 },
		{ "LPLinkSnapshotGenerator", "NSObject", 0, 0 },
	};
	for (size_t i = 0; i < sizeof(k_classes) / sizeof(k_classes[0]); i++) {
		check_class(handle, k_classes[i].name, k_classes[i].super_name,
			k_classes[i].secure_coding, k_classes[i].copying);
	}

	Class base = objc_getClass("LPSpecializationMetadata");
	if (base != Nil) {
		Class sub = objc_allocateClassPair(base, "_TestSub_LPSpecializationMetadata", 0);
		CHECK(sub != Nil);
		if (sub != Nil) {
			objc_registerClassPair(sub);
			id inst = [[sub alloc] init];
			id copy = [inst copy];
			CHECK(inst != nil && copy != nil && copy != inst && [copy isMemberOfClass:sub]);
			[copy release];
			[inst release];
		}
	}

	[pool release];
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
