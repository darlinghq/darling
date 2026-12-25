/* SPDX-License-Identifier: GPL-3.0-only */

#include <stddef.h>
#include <stdint.h>

/*
 * Clean-room minimal stub for EmbeddedOSSupportHost.framework.
 *
 * All 65 exports have UNKNOWN signatures/types in rungs 1-3; every classification
 * (function vs data), C type, and default return/value below is a GUESS per T2 R4.
 * Darling has no BridgeOS / embedded OS co-processor, so stubs report unavailable,
 * disconnected, unsupported, or failure without fabricating state.
 */

#define EOS_EXPORT __attribute__((visibility("default")))

#define EOS_FN_FALSE(name) \
	EOS_EXPORT int name(void); \
	EOS_EXPORT int name(void) { return 0; }

#define EOS_FN_ZERO(name) \
	EOS_EXPORT uint32_t name(void); \
	EOS_EXPORT uint32_t name(void) { return 0; }

#define EOS_FN_NULL(name) \
	EOS_EXPORT void *name(void); \
	EOS_EXPORT void *name(void) { return NULL; }

#define EOS_FN_FAIL(name) \
	EOS_EXPORT int name(void); \
	EOS_EXPORT int name(void) { return -1; }

#define EOS_FN_VOID(name) \
	EOS_EXPORT void name(void); \
	EOS_EXPORT void name(void) {}

#define EOS_FN_STR(name) \
	EOS_EXPORT const char *name(void); \
	EOS_EXPORT const char *name(void) { return "EmbeddedOSSupportHost: unimplemented"; }

#define EOS_DATA_CONST_SCALAR(name) \
	EOS_EXPORT extern const uint64_t name; \
	EOS_EXPORT const uint64_t name = 0;

#define EOS_DATA_CONST_PTR(name) \
	EOS_EXPORT extern const char *const name; \
	EOS_EXPORT const char *const name = NULL;

#define EOS_DATA_CONST_ARRAY(name) \
	EOS_EXPORT extern const char *const name[1]; \
	EOS_EXPORT const char *const name[1] = { NULL };

#define EOS_DATA_STATE_INT(name) \
	EOS_EXPORT extern int name; \
	EOS_EXPORT int name = 0;

#define EOS_DATA_STATE_UINT(name) \
	EOS_EXPORT extern unsigned int name; \
	EOS_EXPORT unsigned int name = 0;

#define EOS_DATA_STATE_BUF(name) \
	EOS_EXPORT extern char name[16]; \
	EOS_EXPORT char name[16] = { 0 };

#define EOS_DATA_STATE_PORTS(name) \
	EOS_EXPORT extern uint16_t name[16]; \
	EOS_EXPORT uint16_t name[16] = { 0 };

/* Group A: statically bound by BridgeXPC (8 symbols, GUESS contracts) */
EOS_FN_NULL(_eos_endpoint_get_ifname)
EOS_FN_ZERO(_eos_endpoint_get_port)
EOS_FN_FAIL(_eos_endpoint_init_sockaddr_in6)
EOS_FN_FALSE(eos_device_is_connected)
EOS_FN_FALSE(eos_device_is_supported)
EOS_FN_FAIL(eos_device_register_event_handler)
EOS_FN_FAIL(eos_device_unregister_event_handler)
EOS_FN_STR(eos_strerror)

/* Group B: functions without listed static client bindings (33 symbols, GUESS contracts) */
EOS_FN_FAIL(_eos_endpoint_connect)
EOS_FN_FAIL(_eos_endpoint_connect_with_deadline)
EOS_FN_NULL(_eos_endpoint_get_addr_in6)
EOS_FN_ZERO(_eos_endpoint_get_ifindex)
EOS_FN_FAIL(_eos_endpoint_init)
EOS_FN_FAIL(_eos_endpoint_init_socket_in6)
EOS_FN_FAIL(_eos_network_fetch_properties)
EOS_FN_FAIL(eos_device_connect)
EOS_FN_FAIL(eos_device_connect_with_timeout)
EOS_FN_FAIL(eos_device_fetch_boot_args)
EOS_FN_FAIL(eos_device_fetch_gestalt_keys)
EOS_FN_FAIL(eos_device_fetch_supported_gestalt_keys_list)
EOS_FN_FAIL(eos_device_force_dfu)
EOS_FN_FAIL(eos_device_force_reset)
EOS_FN_NULL(eos_device_get_addr_in6)
EOS_FN_FALSE(eos_device_get_healed)
EOS_FN_ZERO(eos_device_get_type)
EOS_FN_FAIL(eos_device_init)
EOS_FN_FAIL(eos_device_init_sockaddr_in6)
EOS_FN_FAIL(eos_device_init_socket_in6)
EOS_FN_FALSE(eos_device_is_unresponsive)
EOS_FN_FAIL(eos_device_set_healed)
EOS_FN_NULL(eos_message_create)
EOS_FN_NULL(eos_message_create_reply)
EOS_FN_VOID(eos_message_destroy)
EOS_FN_ZERO(eos_message_get_uint32)
EOS_FN_NULL(eos_message_get_value)
EOS_FN_FAIL(eos_message_receive)
EOS_FN_FAIL(eos_message_send)
EOS_FN_FAIL(eos_message_send_with_reply_sync)
EOS_FN_FAIL(eos_message_set_uint32)
EOS_FN_FAIL(eos_message_set_value)
EOS_FN_STR(eos_strservice)

/* Group B: read-only constant data symbols (20 symbols, GUESS contracts) */
EOS_DATA_CONST_SCALAR(kEOSDefaultConnectTimeoutSec)
EOS_DATA_CONST_PTR(kEOSGestaltKey_ApNonce)
EOS_DATA_CONST_PTR(kEOSGestaltKey_BoardId)
EOS_DATA_CONST_PTR(kEOSGestaltKey_BridgeBuild)
EOS_DATA_CONST_PTR(kEOSGestaltKey_BuildVersion)
EOS_DATA_CONST_PTR(kEOSGestaltKey_CertificateSecurityMode)
EOS_DATA_CONST_PTR(kEOSGestaltKey_ChipID)
EOS_DATA_CONST_PTR(kEOSGestaltKey_EffectiveProductionStatusAp)
EOS_DATA_CONST_PTR(kEOSGestaltKey_EffectiveSecurityModeAp)
EOS_DATA_CONST_PTR(kEOSGestaltKey_HWModelStr)
EOS_DATA_CONST_PTR(kEOSGestaltKey_HardwarePlatform)
EOS_DATA_CONST_PTR(kEOSGestaltKey_HasSEP)
EOS_DATA_CONST_PTR(kEOSGestaltKey_Image4CryptoHashMethod)
EOS_DATA_CONST_PTR(kEOSGestaltKey_Image4Supported)
EOS_DATA_CONST_PTR(kEOSGestaltKey_IsAppleInternal)
EOS_DATA_CONST_PTR(kEOSGestaltKey_SEPNonce)
EOS_DATA_CONST_PTR(kEOSGestaltKey_SerialNumber)
EOS_DATA_CONST_PTR(kEOSGestaltKey_SigningFuse)
EOS_DATA_CONST_PTR(kEOSGestaltKey_UniqueChipID)
EOS_DATA_CONST_ARRAY(kEOSNotificationLabels)

/* Group B: zero-initialized state data symbols (4 symbols, GUESS contracts) */
EOS_DATA_STATE_INT(s_eos_if_fetched)
EOS_DATA_STATE_UINT(s_eos_ifindex)
EOS_DATA_STATE_BUF(s_eos_ifname)
EOS_DATA_STATE_PORTS(s_eos_service_ports)
