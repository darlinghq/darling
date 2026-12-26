/* SPDX-License-Identifier: GPL-3.0-only */

#include <dlfcn.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static const char *const k_default_path =
	"/System/Library/PrivateFrameworks/EmbeddedOSSupportHost.framework"
	"/Versions/A/EmbeddedOSSupportHost";

static const char *const k_all_symbols[65] = {
	/* Group A: endpoint and device functions (8) */
	"_eos_endpoint_get_ifname",
	"_eos_endpoint_get_port",
	"_eos_endpoint_init_sockaddr_in6",
	"eos_device_is_connected",
	"eos_device_is_supported",
	"eos_device_register_event_handler",
	"eos_device_unregister_event_handler",
	"eos_strerror",
	/* Group B: functions (33) */
	"_eos_endpoint_connect",
	"_eos_endpoint_connect_with_deadline",
	"_eos_endpoint_get_addr_in6",
	"_eos_endpoint_get_ifindex",
	"_eos_endpoint_init",
	"_eos_endpoint_init_socket_in6",
	"_eos_network_fetch_properties",
	"eos_device_connect",
	"eos_device_connect_with_timeout",
	"eos_device_fetch_boot_args",
	"eos_device_fetch_gestalt_keys",
	"eos_device_fetch_supported_gestalt_keys_list",
	"eos_device_force_dfu",
	"eos_device_force_reset",
	"eos_device_get_addr_in6",
	"eos_device_get_healed",
	"eos_device_get_type",
	"eos_device_init",
	"eos_device_init_sockaddr_in6",
	"eos_device_init_socket_in6",
	"eos_device_is_unresponsive",
	"eos_device_set_healed",
	"eos_message_create",
	"eos_message_create_reply",
	"eos_message_destroy",
	"eos_message_get_uint32",
	"eos_message_get_value",
	"eos_message_receive",
	"eos_message_send",
	"eos_message_send_with_reply_sync",
	"eos_message_set_uint32",
	"eos_message_set_value",
	"eos_strservice",
	/* Group B: read-only constant data (20) */
	"kEOSDefaultConnectTimeoutSec",
	"kEOSGestaltKey_ApNonce",
	"kEOSGestaltKey_BoardId",
	"kEOSGestaltKey_BridgeBuild",
	"kEOSGestaltKey_BuildVersion",
	"kEOSGestaltKey_CertificateSecurityMode",
	"kEOSGestaltKey_ChipID",
	"kEOSGestaltKey_EffectiveProductionStatusAp",
	"kEOSGestaltKey_EffectiveSecurityModeAp",
	"kEOSGestaltKey_HWModelStr",
	"kEOSGestaltKey_HardwarePlatform",
	"kEOSGestaltKey_HasSEP",
	"kEOSGestaltKey_Image4CryptoHashMethod",
	"kEOSGestaltKey_Image4Supported",
	"kEOSGestaltKey_IsAppleInternal",
	"kEOSGestaltKey_SEPNonce",
	"kEOSGestaltKey_SerialNumber",
	"kEOSGestaltKey_SigningFuse",
	"kEOSGestaltKey_UniqueChipID",
	"kEOSNotificationLabels",
	/* Group B: state data (4) */
	"s_eos_if_fetched",
	"s_eos_ifindex",
	"s_eos_ifname",
	"s_eos_service_ports"
};

typedef int (*eos_fn_int_t)(void);
typedef uint32_t (*eos_fn_u32_t)(void);
typedef void *(*eos_fn_ptr_t)(void);
typedef void (*eos_fn_void_t)(void);
typedef const char *(*eos_fn_str_t)(void);

static void *load_symbol(void *handle, const char *name) {
	void *sym = NULL;
	const char *err = NULL;

	(void)dlerror();
	sym = dlsym(handle, name);
	if (sym == NULL) {
		err = dlerror();
		fprintf(stderr, "FAIL: missing symbol %s: %s\n", name, err ? err : "returned NULL");
	}
	return sym;
}

static int check_int_zero(void *handle, const char *name) {
	void *sym = load_symbol(handle, name);
	eos_fn_int_t fn = NULL;
	int val = 0;

	if (sym == NULL) {
		return 1;
	}
	memcpy(&fn, &sym, sizeof(fn));
	val = fn();
	if (val != 0) {
		fprintf(stderr, "FAIL: %s() returned %d, expected 0\n", name, val);
		return 1;
	}
	return 0;
}

static int check_u32_zero(void *handle, const char *name) {
	void *sym = load_symbol(handle, name);
	eos_fn_u32_t fn = NULL;
	uint32_t val = 0;

	if (sym == NULL) {
		return 1;
	}
	memcpy(&fn, &sym, sizeof(fn));
	val = fn();
	if (val != 0) {
		fprintf(stderr, "FAIL: %s() returned %u, expected 0\n", name, val);
		return 1;
	}
	return 0;
}

static int check_ptr_null(void *handle, const char *name) {
	void *sym = load_symbol(handle, name);
	eos_fn_ptr_t fn = NULL;
	void *val = NULL;

	if (sym == NULL) {
		return 1;
	}
	memcpy(&fn, &sym, sizeof(fn));
	val = fn();
	if (val != NULL) {
		fprintf(stderr, "FAIL: %s() returned non-NULL\n", name);
		return 1;
	}
	return 0;
}

static int check_void_call(void *handle, const char *name) {
	void *sym = load_symbol(handle, name);
	eos_fn_void_t fn = NULL;

	if (sym == NULL) {
		return 1;
	}
	memcpy(&fn, &sym, sizeof(fn));
	fn();
	return 0;
}

static int check_str_nonempty(void *handle, const char *name) {
	void *sym = load_symbol(handle, name);
	eos_fn_str_t fn = NULL;
	const char *val = NULL;

	if (sym == NULL) {
		return 1;
	}
	memcpy(&fn, &sym, sizeof(fn));
	val = fn();
	if (val == NULL || val[0] == '\0') {
		fprintf(stderr, "FAIL: %s() returned NULL or empty string\n", name);
		return 1;
	}
	return 0;
}

int main(int argc, char **argv) {
	const char *path = (argc > 1 && argv[1][0] != '\0') ? argv[1] : k_default_path;
	void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	size_t i = 0;
	int failed = 0;

	if (handle == NULL) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen(%s) failed: %s\n", path, err ? err : "unknown error");
		return 1;
	}

	for (i = 0; i < sizeof(k_all_symbols) / sizeof(k_all_symbols[0]); i++) {
		if (load_symbol(handle, k_all_symbols[i]) == NULL) {
			failed = 1;
		}
	}

	/* Side-effect-free stub calls only (no Fn-Fail, no kEOS* or s_eos_* data symbols). */
	failed |= check_int_zero(handle, "eos_device_is_connected");
	failed |= check_int_zero(handle, "eos_device_is_supported");
	failed |= check_int_zero(handle, "eos_device_is_unresponsive");
	failed |= check_int_zero(handle, "eos_device_get_healed");

	failed |= check_u32_zero(handle, "_eos_endpoint_get_port");
	failed |= check_u32_zero(handle, "_eos_endpoint_get_ifindex");
	failed |= check_u32_zero(handle, "eos_device_get_type");
	failed |= check_u32_zero(handle, "eos_message_get_uint32");

	failed |= check_ptr_null(handle, "_eos_endpoint_get_ifname");
	failed |= check_ptr_null(handle, "_eos_endpoint_get_addr_in6");
	failed |= check_ptr_null(handle, "eos_device_get_addr_in6");
	failed |= check_ptr_null(handle, "eos_message_create");
	failed |= check_ptr_null(handle, "eos_message_create_reply");
	failed |= check_ptr_null(handle, "eos_message_get_value");

	failed |= check_void_call(handle, "eos_message_destroy");

	failed |= check_str_nonempty(handle, "eos_strerror");
	failed |= check_str_nonempty(handle, "eos_strservice");

	if (dlclose(handle) != 0) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlclose() failed: %s\n", err ? err : "unknown error");
		return 1;
	}

	if (failed != 0) {
		return 1;
	}

	puts("PASS: embeddedossupporthost_test");
	return 0;
}
