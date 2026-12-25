/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the Darling stub contract for libAppleSSE.dylib (Rung 6):
   - All 50 exact symbols resolve via dlsym(RTLD_DEFAULT, ...)
   - Representative plain C and overloaded exports return GUESS values
   - Non-NULL out-pointers are zeroed/nulled; NULL out-pointers tolerated
   - Notification handler blocks are never invoked
   - stderr emits libAppleSSE.dylib + symbol name
   This does NOT verify real macOS Secure Element semantics. */

#include <dlfcn.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

typedef int (*sse_c_fn)(void);
typedef int (*sse_auth_ext_fn)(int, const void *, unsigned int, const void *,
	const void *, const void *, const void *, unsigned char, void *,
	const void **, const void **, const void **, const void **);
typedef int (*sse_timeout_fn)(const void *, const void *, const void *,
	const void *, unsigned short *, const void **);
typedef int (*sse_efface_fn)(void (^)(int));
typedef int (*sse_efface_q_fn)(void *, void (^)(int));

static const char *const kAllSymbols[50] = {
	"SSEEffaceAuthorizationRandom",
	"SSEEnableOffWristAuthorization",
	"SSEGetAttV2AuthKey",
	"SSEGetAuthKeySharingState",
	"SSEGetCertificate",
	"SSEGetCertificateExpirationDate",
	"SSEGetEntangledAuthorizationRandom",
	"SSEGetHostChallenge",
	"SSEGetSignedDeviceData",
	"SSEGetVersion",
	"SSEIsFeatureSupported",
	"SSEIsOffWristAuthorizationEnabled",
	"SSEIssueNewCertificate",
	"SSEPerformAuthKeySharing",
	"SSESetSEPubKey",
	"SSEUseEntangledAuthorizationRandom",
	"_sseDoNotIssueNewBAACertificate",
	"_sseSkipSEAvailabilityCheck",
	"_Z12SSEAuthorize20SSEAuthorizationTypePK8__CFDataS2_S2_S2_S2_P22SSEValidationMechanismPS2_",
	"_Z12SSEAuthorize20SSEAuthorizationTypePK8__CFDatajS2_S2_S2_S2_P22SSEValidationMechanismPS2_",
	"_Z12SSEAuthorize20SSEAuthorizationTypePK8__CFDatajS2_S2_S2_S2_P22SSEValidationMechanismPS2_S5_S5_",
	"_Z12SSEAuthorize20SSEAuthorizationTypePK8__CFDatajS2_S2_S2_S2_hP22SSEValidationMechanismPS2_S5_S5_",
	"_Z12SSEAuthorize20SSEAuthorizationTypePK8__CFDatajS2_S2_S2_S2_hP22SSEValidationMechanismPS2_S5_S5_PPK9__CFArray",
	"_Z17SSESetBlessedUserj",
	"_Z17SSESetBlessedUserjPKh",
	"_Z19SSEAuthorizeWithPIN20SSEAuthorizationTypePK8__CFDataS2_S2_S2_S2_P22SSEValidationMechanismPS2_S5_",
	"_Z19SSEAuthorizeWithPIN20SSEAuthorizationTypePK8__CFDatajS2_S2_S2_S2_P22SSEValidationMechanismPS2_S5_",
	"_Z19SSEAuthorizeWithPIN20SSEAuthorizationTypePK8__CFDatajS2_S2_S2_S2_P22SSEValidationMechanismPS2_S5_S5_S5_",
	"_Z19SSEAuthorizeWithPIN20SSEAuthorizationTypePK8__CFDatajS2_S2_S2_S2_hP22SSEValidationMechanismPS2_S5_S5_S5_",
	"_Z19SSEAuthorizeWithPIN20SSEAuthorizationTypePK8__CFDatajS2_S2_S2_S2_hP22SSEValidationMechanismPS2_S5_S5_S5_PPK9__CFArray",
	"_Z21SSEGetRosePairingInfoPK8__CFDataS1_S1_PS1_",
	"_Z21SSEGetRosePairingInfoPK8__CFDataS1_S1_S1_S1_PS1_",
	"_Z23SSEAuthorizeAndSignAPDU20SSEAuthorizationTypePK8__CFDatajS2_S2_S2_S2_S2_PS2_",
	"_Z23SSEAuthorizeAndSignAPDU20SSEAuthorizationTypePK8__CFDatajS2_S2_S2_S2_S2_hPS2_S3_S3_PPK9__CFArray",
	"_Z23SSEGetActivationTimeoutPK8__CFDataS1_S1_S1_PtPS1_",
	"_Z23SSEGetActivationTimeoutjPK8__CFDataS1_S1_S1_PtPS1_",
	"_Z25SSEGetAuthorizationRandomPK8__CFDataPS1_S2_",
	"_Z25SSEGetAuthorizationRandomjPK8__CFDataPS1_S2_",
	"_Z27SSEEvaluateSecureElementACLPK8__CFDataS1_S1_S1_PK10__CFStringS1_PS1_S5_",
	"_Z27SSEEvaluateSecureElementACLPK8__CFDataS1_S1_S1_PK10__CFStringS1_hPS1_S5_",
	"_Z27SSEEvaluateSecureElementACLPK8__CFDatajS1_S1_S1_PK10__CFStringS1_hPS1_S5_",
	"_Z32SSEAuthorizeAndSignECommerceBlobPK8__CFDatajS1_bS1_S1_S1_S1_PS1_",
	"_Z32SSEAuthorizeAndSignECommerceBlobPK8__CFDatajS1_bS1_S1_S1_S1_hPS1_S2_S2_",
	"_Z32SSEAuthorizeAndSignECommerceBlobPK8__CFDatajS1_bS1_S1_S1_S1_hPS1_S2_S2_PPK9__CFArray",
	"_Z32SSECreateSecureElementACLRequestPK8__CFDataS1_S1_PS1_S2_",
	"_Z32SSECreateSecureElementACLRequestjPK8__CFDataS1_S1_PS1_S2_",
	"_Z35SSESetEffacementNotificationHandlerPU28objcproto17OS_dispatch_queue8NSObjectU13block_pointerFv19SSEEffacementReasonE",
	"_Z35SSESetEffacementNotificationHandlerU13block_pointerFv19SSEEffacementReasonE",
	"_Z42SSESetAuthKeyRevocationNotificationHandlerPU28objcproto17OS_dispatch_queue8NSObjectU13block_pointerFv26SSEAuthKeyRevocationReasonE",
	"_Z42SSESetAuthKeyRevocationNotificationHandlerU13block_pointerFv26SSEAuthKeyRevocationReasonE",
};

extern int SSEGetCertificate(void);
extern int SSEGetVersion(void);
extern int _sseDoNotIssueNewBAACertificate(void);

static int dup2_eintr(int oldfd, int newfd)
{
	int rc;
	do {
		rc = dup2(oldfd, newfd);
	} while (rc < 0 && errno == EINTR);
	return rc;
}

static int capture_stderr_begin(int *saved_fd, int pfd[2])
{
	if (fflush(stderr) != 0) {
		return -1;
	}
	*saved_fd = dup(STDERR_FILENO);
	if (*saved_fd < 0 || pipe(pfd) != 0) {
		if (*saved_fd >= 0) {
			close(*saved_fd);
			*saved_fd = -1;
		}
		return -1;
	}
	if (dup2_eintr(pfd[1], STDERR_FILENO) < 0) {
		close(pfd[0]);
		close(pfd[1]);
		pfd[0] = -1;
		pfd[1] = -1;
		close(*saved_fd);
		*saved_fd = -1;
		return -1;
	}
	close(pfd[1]);
	pfd[1] = -1;
	return 0;
}

static int capture_stderr_end(int saved_fd, int pfd[2], char *buf, size_t buf_sz)
{
	size_t used = 0;
	int rc = 0;
	fflush(stderr);
	if (dup2_eintr(saved_fd, STDERR_FILENO) < 0) {
		rc = -1;
	}
	close(saved_fd);
	if (pfd[1] >= 0) {
		close(pfd[1]);
		pfd[1] = -1;
	}
	while (rc == 0 && used + 1 < buf_sz) {
		ssize_t n = read(pfd[0], buf + used, buf_sz - 1 - used);
		if (n < 0 && errno == EINTR) {
			continue;
		}
		if (n < 0) {
			rc = -1;
			break;
		}
		if (n == 0) {
			break;
		}
		used += (size_t)n;
	}
	buf[used] = '\0';
	close(pfd[0]);
	pfd[0] = -1;
	return rc;
}

int main(void)
{
	int failures = 0;
	void *syms[50];
	printf("NOTE libAppleSSE_test: verifies Darling stub contract only (Rung 6, NOT macOS semantics)\n");

	for (size_t i = 0; i < 50; ++i) {
		(void)dlerror();
		syms[i] = dlsym(RTLD_DEFAULT, kAllSymbols[i]);
		if (syms[i] == NULL) {
			printf("FAIL dlsym %s returned NULL\n", kAllSymbols[i]);
			++failures;
		}
	}
	if (failures != 0) {
		printf("FAIL libAppleSSE: %d missing symbol(s)\n", failures);
		return 1;
	}

	int saved_fd = -1;
	int pfd[2] = { -1, -1 };
	char buf[4096];
	if (capture_stderr_begin(&saved_fd, pfd) != 0) {
		printf("FAIL stderr capture setup\n");
		return 1;
	}

	/* Representative plain C calls (linked + dlsym) */
	if (SSEGetCertificate() != -1 || SSEGetVersion() != 0 ||
	    _sseDoNotIssueNewBAACertificate() != 0) {
		printf("FAIL plain C GUESS return mismatch\n");
		++failures;
	}
	if (((sse_c_fn)syms[10])() != 0 || ((sse_c_fn)syms[17])() != 0 ||
	    ((sse_c_fn)syms[0])() != -1) {
		printf("FAIL plain C dlsym GUESS return mismatch\n");
		++failures;
	}

	/* Representative overloaded calls with out-pointers + NULL tolerance */
	const void *sentinel = (const void *)(uintptr_t)0x1;
	const void *d1 = sentinel, *d2 = sentinel, *d3 = sentinel, *arr = sentinel;
	sse_auth_ext_fn auth_fn = (sse_auth_ext_fn)syms[22];
	if (auth_fn(0, NULL, 0, NULL, NULL, NULL, NULL, 0, NULL, &d1, &d2, &d3, &arr) != -1 ||
	    d1 != NULL || d2 != NULL || d3 != NULL || arr != NULL) {
		printf("FAIL SSEAuthorize out-ptr clearing\n");
		++failures;
	}
	if (auth_fn(0, NULL, 0, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL) != -1) {
		printf("FAIL SSEAuthorize NULL out-ptr tolerance\n");
		++failures;
	}

	unsigned short tmo = 0x1234;
	const void *td = sentinel;
	sse_timeout_fn timeout_fn = (sse_timeout_fn)syms[34];
	if (timeout_fn(NULL, NULL, NULL, NULL, &tmo, &td) != -1 || tmo != 0 || td != NULL) {
		printf("FAIL SSEGetActivationTimeout out-ptr clearing\n");
		++failures;
	}
	if (timeout_fn(NULL, NULL, NULL, NULL, NULL, NULL) != -1) {
		printf("FAIL SSEGetActivationTimeout NULL out-ptr tolerance\n");
		++failures;
	}

	/* Notification handlers (incl. PassKitCore-bound #48) must never invoke block */
	__block int invoked = 0;
	void (^blk)(int) = ^(int reason) {
		(void)reason;
		invoked = 1;
	};
	sse_efface_fn eff_fn = (sse_efface_fn)syms[47];
	sse_efface_q_fn eff_q_fn = (sse_efface_q_fn)syms[46];
	if (eff_fn(NULL) != 0 || eff_fn(blk) != 0 ||
	    eff_q_fn(NULL, NULL) != 0 || eff_q_fn(NULL, blk) != 0 || invoked != 0) {
		printf("FAIL notification handler contract (invoked=%d)\n", invoked);
		++failures;
	}

	if (capture_stderr_end(saved_fd, pfd, buf, sizeof(buf)) != 0) {
		printf("FAIL stderr restore/read\n");
		++failures;
	}
	if (strstr(buf, "STUB: libAppleSSE.dylib: SSEGetCertificate\n") == NULL ||
	    strstr(buf, "STUB: libAppleSSE.dylib: SSESetEffacementNotificationHandler\n") == NULL) {
		printf("FAIL stderr diagnostic missing (got: %s)\n", buf);
		++failures;
	}

	if (failures != 0) {
		printf("FAIL libAppleSSE: %d failure(s)\n", failures);
		return 1;
	}
	printf("PASS libAppleSSE: 50/50 stub exports ok (Rung 6, NOT macOS semantics)\n");
	return 0;
}
