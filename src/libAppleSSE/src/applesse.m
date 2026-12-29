/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/*
 * Clean-room minimal stub for libAppleSSE.dylib (compat 1.0.0, current 1.0.0).
 * Exports the exact 50 Rung 5 symbol names (18 plain C, 32 Itanium-mangled
 * overloads) with zero runtime framework dependencies beyond libSystem.B.dylib.
 *
 * Return types, plain C parameter lists, enum widths/values, and struct layouts
 * are UNKNOWN at Rung 5; all return types/values below are GUESS.
 * This does NOT implement macOS Secure Element semantics.
 */

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>

#if __has_feature(objc_arc)
#error "applesse.m must be compiled with MRC (-fno-objc-arc)"
#endif

struct __CFData;
struct __CFString;
struct __CFArray;
struct SSEValidationMechanism;

enum SSEAuthorizationType { SSEAuthorizationTypeUnknown = 0 };
enum SSEEffacementReason { SSEEffacementReasonUnknown = 0 };
enum SSEAuthKeyRevocationReason { SSEAuthKeyRevocationReasonUnknown = 0 };

@protocol OS_dispatch_queue;
@class NSObject;

typedef const struct __CFData *sse_data_t;
typedef const struct __CFString *sse_str_t;
typedef const struct __CFArray *sse_arr_t;
typedef struct SSEValidationMechanism *sse_vm_t;

#define SSE_EXPORT __attribute__((visibility("default")))
#define SSE_OVL __attribute__((visibility("default"), overloadable))

static inline void sse_log(const char *sym)
{
	int saved = errno;
	fprintf(stderr, "STUB: libAppleSSE.dylib: %s\n", sym);
	errno = saved;
}

static inline void sse_clr_d(sse_data_t *p) { if (p != NULL) *p = NULL; }
static inline void sse_clr_a(sse_arr_t *p) { if (p != NULL) *p = NULL; }
static inline void sse_clr_u(unsigned short *p) { if (p != NULL) *p = 0; }

/* 16 plain C _SSE* exports (signatures UNKNOWN; return type/value GUESS) */
#define SSE_C_UNAVAIL(name) SSE_EXPORT int name(void) { sse_log(#name); return -1; }
#define SSE_C_ZERO(name) SSE_EXPORT int name(void) { sse_log(#name); return 0; }

SSE_C_UNAVAIL(SSEEffaceAuthorizationRandom)
SSE_C_UNAVAIL(SSEEnableOffWristAuthorization)
SSE_C_UNAVAIL(SSEGetAttV2AuthKey)
SSE_C_UNAVAIL(SSEGetAuthKeySharingState)
SSE_C_UNAVAIL(SSEGetCertificate)
SSE_C_UNAVAIL(SSEGetCertificateExpirationDate)
SSE_C_UNAVAIL(SSEGetEntangledAuthorizationRandom)
SSE_C_UNAVAIL(SSEGetHostChallenge)
SSE_C_UNAVAIL(SSEGetSignedDeviceData)
SSE_C_ZERO(SSEGetVersion)
SSE_C_ZERO(SSEIsFeatureSupported)
SSE_C_ZERO(SSEIsOffWristAuthorizationEnabled)
SSE_C_UNAVAIL(SSEIssueNewCertificate)
SSE_C_UNAVAIL(SSEPerformAuthKeySharing)
SSE_C_UNAVAIL(SSESetSEPubKey)
SSE_C_UNAVAIL(SSEUseEntangledAuthorizationRandom)

/* 2 plain C __sse* exports (signatures UNKNOWN; return type/value GUESS) */
SSE_C_ZERO(_sseDoNotIssueNewBAACertificate)
SSE_C_ZERO(_sseSkipSEAvailabilityCheck)

/* SSEAuthorize (5 overloads) */
SSE_OVL int SSEAuthorize(enum SSEAuthorizationType t, sse_data_t a1, sse_data_t a2,
	sse_data_t a3, sse_data_t a4, sse_data_t a5, sse_vm_t vm, sse_data_t *o1)
{
	(void)t; (void)a1; (void)a2; (void)a3; (void)a4; (void)a5; (void)vm;
	sse_clr_d(o1); sse_log("SSEAuthorize"); return -1;
}
SSE_OVL int SSEAuthorize(enum SSEAuthorizationType t, sse_data_t a1, unsigned int f,
	sse_data_t a2, sse_data_t a3, sse_data_t a4, sse_data_t a5, sse_vm_t vm,
	sse_data_t *o1)
{
	(void)t; (void)a1; (void)f; (void)a2; (void)a3; (void)a4; (void)a5; (void)vm;
	sse_clr_d(o1); sse_log("SSEAuthorize"); return -1;
}
SSE_OVL int SSEAuthorize(enum SSEAuthorizationType t, sse_data_t a1, unsigned int f,
	sse_data_t a2, sse_data_t a3, sse_data_t a4, sse_data_t a5, sse_vm_t vm,
	sse_data_t *o1, sse_data_t *o2, sse_data_t *o3)
{
	(void)t; (void)a1; (void)f; (void)a2; (void)a3; (void)a4; (void)a5; (void)vm;
	sse_clr_d(o1); sse_clr_d(o2); sse_clr_d(o3); sse_log("SSEAuthorize"); return -1;
}
SSE_OVL int SSEAuthorize(enum SSEAuthorizationType t, sse_data_t a1, unsigned int f,
	sse_data_t a2, sse_data_t a3, sse_data_t a4, sse_data_t a5, unsigned char b,
	sse_vm_t vm, sse_data_t *o1, sse_data_t *o2, sse_data_t *o3)
{
	(void)t; (void)a1; (void)f; (void)a2; (void)a3; (void)a4; (void)a5; (void)b; (void)vm;
	sse_clr_d(o1); sse_clr_d(o2); sse_clr_d(o3); sse_log("SSEAuthorize"); return -1;
}
SSE_OVL int SSEAuthorize(enum SSEAuthorizationType t, sse_data_t a1, unsigned int f,
	sse_data_t a2, sse_data_t a3, sse_data_t a4, sse_data_t a5, unsigned char b,
	sse_vm_t vm, sse_data_t *o1, sse_data_t *o2, sse_data_t *o3, sse_arr_t *oa)
{
	(void)t; (void)a1; (void)f; (void)a2; (void)a3; (void)a4; (void)a5; (void)b; (void)vm;
	sse_clr_d(o1); sse_clr_d(o2); sse_clr_d(o3); sse_clr_a(oa);
	sse_log("SSEAuthorize"); return -1;
}

/* SSESetBlessedUser (2 overloads) */
SSE_OVL int SSESetBlessedUser(unsigned int uid)
{
	(void)uid; sse_log("SSESetBlessedUser"); return -1;
}
SSE_OVL int SSESetBlessedUser(unsigned int uid, const unsigned char *key)
{
	(void)uid; (void)key; sse_log("SSESetBlessedUser"); return -1;
}

/* SSEAuthorizeWithPIN (5 overloads) */
SSE_OVL int SSEAuthorizeWithPIN(enum SSEAuthorizationType t, sse_data_t a1,
	sse_data_t a2, sse_data_t a3, sse_data_t a4, sse_data_t a5, sse_vm_t vm,
	sse_data_t *o1, sse_data_t *o2)
{
	(void)t; (void)a1; (void)a2; (void)a3; (void)a4; (void)a5; (void)vm;
	sse_clr_d(o1); sse_clr_d(o2); sse_log("SSEAuthorizeWithPIN"); return -1;
}
SSE_OVL int SSEAuthorizeWithPIN(enum SSEAuthorizationType t, sse_data_t a1,
	unsigned int f, sse_data_t a2, sse_data_t a3, sse_data_t a4, sse_data_t a5,
	sse_vm_t vm, sse_data_t *o1, sse_data_t *o2)
{
	(void)t; (void)a1; (void)f; (void)a2; (void)a3; (void)a4; (void)a5; (void)vm;
	sse_clr_d(o1); sse_clr_d(o2); sse_log("SSEAuthorizeWithPIN"); return -1;
}
SSE_OVL int SSEAuthorizeWithPIN(enum SSEAuthorizationType t, sse_data_t a1,
	unsigned int f, sse_data_t a2, sse_data_t a3, sse_data_t a4, sse_data_t a5,
	sse_vm_t vm, sse_data_t *o1, sse_data_t *o2, sse_data_t *o3, sse_data_t *o4)
{
	(void)t; (void)a1; (void)f; (void)a2; (void)a3; (void)a4; (void)a5; (void)vm;
	sse_clr_d(o1); sse_clr_d(o2); sse_clr_d(o3); sse_clr_d(o4);
	sse_log("SSEAuthorizeWithPIN"); return -1;
}
SSE_OVL int SSEAuthorizeWithPIN(enum SSEAuthorizationType t, sse_data_t a1,
	unsigned int f, sse_data_t a2, sse_data_t a3, sse_data_t a4, sse_data_t a5,
	unsigned char b, sse_vm_t vm, sse_data_t *o1, sse_data_t *o2,
	sse_data_t *o3, sse_data_t *o4)
{
	(void)t; (void)a1; (void)f; (void)a2; (void)a3; (void)a4; (void)a5; (void)b; (void)vm;
	sse_clr_d(o1); sse_clr_d(o2); sse_clr_d(o3); sse_clr_d(o4);
	sse_log("SSEAuthorizeWithPIN"); return -1;
}
SSE_OVL int SSEAuthorizeWithPIN(enum SSEAuthorizationType t, sse_data_t a1,
	unsigned int f, sse_data_t a2, sse_data_t a3, sse_data_t a4, sse_data_t a5,
	unsigned char b, sse_vm_t vm, sse_data_t *o1, sse_data_t *o2,
	sse_data_t *o3, sse_data_t *o4, sse_arr_t *oa)
{
	(void)t; (void)a1; (void)f; (void)a2; (void)a3; (void)a4; (void)a5; (void)b; (void)vm;
	sse_clr_d(o1); sse_clr_d(o2); sse_clr_d(o3); sse_clr_d(o4); sse_clr_a(oa);
	sse_log("SSEAuthorizeWithPIN"); return -1;
}

/* SSEGetRosePairingInfo (2 overloads) */
SSE_OVL int SSEGetRosePairingInfo(sse_data_t a1, sse_data_t a2, sse_data_t a3,
	sse_data_t *o1)
{
	(void)a1; (void)a2; (void)a3;
	sse_clr_d(o1); sse_log("SSEGetRosePairingInfo"); return -1;
}
SSE_OVL int SSEGetRosePairingInfo(sse_data_t a1, sse_data_t a2, sse_data_t a3,
	sse_data_t a4, sse_data_t a5, sse_data_t *o1)
{
	(void)a1; (void)a2; (void)a3; (void)a4; (void)a5;
	sse_clr_d(o1); sse_log("SSEGetRosePairingInfo"); return -1;
}

/* SSEAuthorizeAndSignAPDU (2 overloads) */
SSE_OVL int SSEAuthorizeAndSignAPDU(enum SSEAuthorizationType t, sse_data_t a1,
	unsigned int f, sse_data_t a2, sse_data_t a3, sse_data_t a4, sse_data_t a5,
	sse_data_t a6, sse_data_t *o1)
{
	(void)t; (void)a1; (void)f; (void)a2; (void)a3; (void)a4; (void)a5; (void)a6;
	sse_clr_d(o1); sse_log("SSEAuthorizeAndSignAPDU"); return -1;
}
SSE_OVL int SSEAuthorizeAndSignAPDU(enum SSEAuthorizationType t, sse_data_t a1,
	unsigned int f, sse_data_t a2, sse_data_t a3, sse_data_t a4, sse_data_t a5,
	sse_data_t a6, unsigned char b, sse_data_t *o1, sse_data_t *o2,
	sse_data_t *o3, sse_arr_t *oa)
{
	(void)t; (void)a1; (void)f; (void)a2; (void)a3; (void)a4; (void)a5; (void)a6; (void)b;
	sse_clr_d(o1); sse_clr_d(o2); sse_clr_d(o3); sse_clr_a(oa);
	sse_log("SSEAuthorizeAndSignAPDU"); return -1;
}

/* SSEGetActivationTimeout (2 overloads) */
SSE_OVL int SSEGetActivationTimeout(sse_data_t a1, sse_data_t a2, sse_data_t a3,
	sse_data_t a4, unsigned short *tmo, sse_data_t *o1)
{
	(void)a1; (void)a2; (void)a3; (void)a4;
	sse_clr_u(tmo); sse_clr_d(o1); sse_log("SSEGetActivationTimeout"); return -1;
}
SSE_OVL int SSEGetActivationTimeout(unsigned int f, sse_data_t a1, sse_data_t a2,
	sse_data_t a3, sse_data_t a4, unsigned short *tmo, sse_data_t *o1)
{
	(void)f; (void)a1; (void)a2; (void)a3; (void)a4;
	sse_clr_u(tmo); sse_clr_d(o1); sse_log("SSEGetActivationTimeout"); return -1;
}

/* SSEGetAuthorizationRandom (2 overloads) */
SSE_OVL int SSEGetAuthorizationRandom(sse_data_t a1, sse_data_t *o1, sse_data_t *o2)
{
	(void)a1;
	sse_clr_d(o1); sse_clr_d(o2); sse_log("SSEGetAuthorizationRandom"); return -1;
}
SSE_OVL int SSEGetAuthorizationRandom(unsigned int f, sse_data_t a1,
	sse_data_t *o1, sse_data_t *o2)
{
	(void)f; (void)a1;
	sse_clr_d(o1); sse_clr_d(o2); sse_log("SSEGetAuthorizationRandom"); return -1;
}

/* SSEEvaluateSecureElementACL (3 overloads) */
SSE_OVL int SSEEvaluateSecureElementACL(sse_data_t a1, sse_data_t a2, sse_data_t a3,
	sse_data_t a4, sse_str_t s, sse_data_t a5, sse_data_t *o1, sse_data_t *o2)
{
	(void)a1; (void)a2; (void)a3; (void)a4; (void)s; (void)a5;
	sse_clr_d(o1); sse_clr_d(o2); sse_log("SSEEvaluateSecureElementACL"); return -1;
}
SSE_OVL int SSEEvaluateSecureElementACL(sse_data_t a1, sse_data_t a2, sse_data_t a3,
	sse_data_t a4, sse_str_t s, sse_data_t a5, unsigned char b,
	sse_data_t *o1, sse_data_t *o2)
{
	(void)a1; (void)a2; (void)a3; (void)a4; (void)s; (void)a5; (void)b;
	sse_clr_d(o1); sse_clr_d(o2); sse_log("SSEEvaluateSecureElementACL"); return -1;
}
SSE_OVL int SSEEvaluateSecureElementACL(sse_data_t a1, unsigned int f, sse_data_t a2,
	sse_data_t a3, sse_data_t a4, sse_str_t s, sse_data_t a5, unsigned char b,
	sse_data_t *o1, sse_data_t *o2)
{
	(void)a1; (void)f; (void)a2; (void)a3; (void)a4; (void)s; (void)a5; (void)b;
	sse_clr_d(o1); sse_clr_d(o2); sse_log("SSEEvaluateSecureElementACL"); return -1;
}

/* SSEAuthorizeAndSignECommerceBlob (3 overloads) */
SSE_OVL int SSEAuthorizeAndSignECommerceBlob(sse_data_t a1, unsigned int f,
	sse_data_t a2, bool flag, sse_data_t a3, sse_data_t a4, sse_data_t a5,
	sse_data_t a6, sse_data_t *o1)
{
	(void)a1; (void)f; (void)a2; (void)flag; (void)a3; (void)a4; (void)a5; (void)a6;
	sse_clr_d(o1); sse_log("SSEAuthorizeAndSignECommerceBlob"); return -1;
}
SSE_OVL int SSEAuthorizeAndSignECommerceBlob(sse_data_t a1, unsigned int f,
	sse_data_t a2, bool flag, sse_data_t a3, sse_data_t a4, sse_data_t a5,
	sse_data_t a6, unsigned char b, sse_data_t *o1, sse_data_t *o2, sse_data_t *o3)
{
	(void)a1; (void)f; (void)a2; (void)flag; (void)a3; (void)a4; (void)a5; (void)a6; (void)b;
	sse_clr_d(o1); sse_clr_d(o2); sse_clr_d(o3);
	sse_log("SSEAuthorizeAndSignECommerceBlob"); return -1;
}
SSE_OVL int SSEAuthorizeAndSignECommerceBlob(sse_data_t a1, unsigned int f,
	sse_data_t a2, bool flag, sse_data_t a3, sse_data_t a4, sse_data_t a5,
	sse_data_t a6, unsigned char b, sse_data_t *o1, sse_data_t *o2,
	sse_data_t *o3, sse_arr_t *oa)
{
	(void)a1; (void)f; (void)a2; (void)flag; (void)a3; (void)a4; (void)a5; (void)a6; (void)b;
	sse_clr_d(o1); sse_clr_d(o2); sse_clr_d(o3); sse_clr_a(oa);
	sse_log("SSEAuthorizeAndSignECommerceBlob"); return -1;
}

/* SSECreateSecureElementACLRequest (2 overloads) */
SSE_OVL int SSECreateSecureElementACLRequest(sse_data_t a1, sse_data_t a2,
	sse_data_t a3, sse_data_t *o1, sse_data_t *o2)
{
	(void)a1; (void)a2; (void)a3;
	sse_clr_d(o1); sse_clr_d(o2); sse_log("SSECreateSecureElementACLRequest"); return -1;
}
SSE_OVL int SSECreateSecureElementACLRequest(unsigned int f, sse_data_t a1,
	sse_data_t a2, sse_data_t a3, sse_data_t *o1, sse_data_t *o2)
{
	(void)f; (void)a1; (void)a2; (void)a3;
	sse_clr_d(o1); sse_clr_d(o2); sse_log("SSECreateSecureElementACLRequest"); return -1;
}

/* Notification handlers (4 overloads; never invoke block, never dereference queue) */
SSE_OVL int SSESetEffacementNotificationHandler(NSObject<OS_dispatch_queue> *queue,
	void (^handler)(enum SSEEffacementReason))
{
	(void)queue; (void)handler;
	sse_log("SSESetEffacementNotificationHandler"); return 0;
}
SSE_OVL int SSESetEffacementNotificationHandler(void (^handler)(enum SSEEffacementReason))
{
	(void)handler;
	sse_log("SSESetEffacementNotificationHandler"); return 0;
}
SSE_OVL int SSESetAuthKeyRevocationNotificationHandler(NSObject<OS_dispatch_queue> *queue,
	void (^handler)(enum SSEAuthKeyRevocationReason))
{
	(void)queue; (void)handler;
	sse_log("SSESetAuthKeyRevocationNotificationHandler"); return 0;
}
SSE_OVL int SSESetAuthKeyRevocationNotificationHandler(void (^handler)(enum SSEAuthKeyRevocationReason))
{
	(void)handler;
	sse_log("SSESetAuthKeyRevocationNotificationHandler"); return 0;
}
