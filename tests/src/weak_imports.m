// Copyright (C) 2026 Lubos Dolezel
//
// Calls that applications built for current macOS import weakly: an HTTP CONNECT proxy configuration,
// sqlite3_vtab_in(), xar_get_safe_path() and the descriptor of a mesh render pipeline.

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// The headers of these three are not all part of the SDK a test builds against.
extern id nw_endpoint_create_host(const char *hostname, const char *port);
extern id nw_proxy_config_create_http_connect(id proxy_endpoint, id proxy_tls_options);
extern void nw_proxy_config_add_match_domain(id config, const char *match_domain);

extern int sqlite3_vtab_in(void *info, int constraint, int handle);
extern int sqlite3_vtab_in_first(void *value, void **out);
extern int sqlite3_vtab_in_next(void *value, void **out);

extern void *xar_open(const char *file, int32_t flags);
extern int xar_close(void *x);
extern void *xar_add_frombuffer(void *x, void *parent, const char *name, char *buffer, size_t length);
extern char *xar_get_safe_path(void *f);

static unsigned checks, failures;

static void expect(int condition, const char *label) {
	checks++;
	if (!condition) {
		failures++;
		printf("FAIL: %s\n", label);
	}
}

static int safePathIs(void *file, const char *expected) {
	char *path = xar_get_safe_path(file);
	int same = expected ? (path && !strcmp(path, expected)) : !path;
	if (!same)
		printf("safe path: %s\n", path ? path : "(null)");
	free(path);
	return same;
}

static void testProxy(void) {
	id endpoint = nw_endpoint_create_host("proxy.invalid", "8080");
	id config = nw_proxy_config_create_http_connect(endpoint, nil);
	expect(config != nil, "proxy configuration");
	nw_proxy_config_add_match_domain(config, "example.invalid");
	[config release];
}

static void testSQLite(void) {
	void *value = &value;
	expect(sqlite3_vtab_in(NULL, 0, -1) == 0, "no IN constraint is processed all at once");
	expect(sqlite3_vtab_in_first(NULL, &value) != 0 && value == NULL, "vtab_in_first fails");
	value = &value;
	expect(sqlite3_vtab_in_next(NULL, &value) != 0 && value == NULL, "vtab_in_next fails");
}

static void testXar(void) {
	char archive[] = "/tmp/weak_imports.XXXXXX";
	char data[] = "x";
	close(mkstemp(archive));
	void *x = xar_open(archive, 1 /* WRITE */);
	expect(x != NULL, "xar_open");
	if (!x)
		return;
	expect(safePathIs(xar_add_frombuffer(x, NULL, "plain.txt", data, 1), "plain.txt"), "plain name");
	expect(safePathIs(xar_add_frombuffer(x, NULL, "../up.txt", data, 1), "..:up.txt"), "name with ../");
	expect(safePathIs(xar_add_frombuffer(x, NULL, "/abs.txt", data, 1), ":abs.txt"), "absolute name");
	expect(safePathIs(xar_add_frombuffer(x, NULL, "a/../../b", data, 1), "a:..:..:b"), "name with inner ..");
	expect(safePathIs(xar_add_frombuffer(x, NULL, "..", data, 1), NULL), "name ..");
	xar_close(x);
	unlink(archive);
}

// Metal is not supported in 32-bit processes.
#if __LP64__
static void testMeshDescriptor(void) {
	MTLMeshRenderPipelineDescriptor *descriptor = [MTLMeshRenderPipelineDescriptor new];
	expect(descriptor.rasterSampleCount == 1 && descriptor.rasterizationEnabled, "mesh descriptor defaults");
	expect(descriptor.maxVertexAmplificationCount == 1, "default amplification count");
	descriptor.label = @"mesh";
	descriptor.payloadMemoryLength = 32;
	MTLMeshRenderPipelineDescriptor *copy = [descriptor copy];
	expect([copy.label isEqual:@"mesh"] && copy.payloadMemoryLength == 32, "mesh descriptor copy");
	[descriptor reset];
	expect(descriptor.label == nil && descriptor.payloadMemoryLength == 0, "mesh descriptor reset");
	[copy release];
	[descriptor release];
}
#endif

int main(void) {
	@autoreleasepool {
		testProxy();
		testSQLite();
		testXar();
#if __LP64__
		testMeshDescriptor();
#endif
	}
	printf("%u checks, %u failures\n", checks, failures);
	return failures != 0;
}
