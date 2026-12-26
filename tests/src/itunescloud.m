// CFLAGS: -Isrc/private-frameworks/iTunesCloud/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework iTunesCloud -framework ProtocolBuffer -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for iTunesCloud.framework (MRC). */

#if !defined(__LP64__)
#error "itunescloud.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <iTunesCloud/iTunesCloud.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "itunescloud.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/iTunesCloud.framework/Versions/A/iTunesCloud";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_ICActiveUserIdentityDidChangeNotification", "_OBJC_CLASS_$_ICACAccountVerificationOperation", "_OBJC_CLASS_$_ICADIProvisionSession",
	"_OBJC_CLASS_$_ICADIUtilities", "_OBJC_CLASS_$_ICAMSBagAdapter", "_OBJC_CLASS_$_ICAVAssetDownloadURLSession", "_OBJC_CLASS_$_ICAddToWishListRequest",
	"_OBJC_CLASS_$_ICAddToWishListResponse", "_OBJC_CLASS_$_ICAgeVerificationManager", "_OBJC_CLASS_$_ICAgeVerificationState",
	"_OBJC_CLASS_$_ICAgeVerifier", "_OBJC_CLASS_$_ICAsyncBlockOperation", "_OBJC_CLASS_$_ICAsyncOperation",
	"_OBJC_CLASS_$_ICAuthServiceClientTokenProviderDebugConfiguration", "_OBJC_CLASS_$_ICAuthorizeMachineRequest",
	"_OBJC_CLASS_$_ICAuthorizeMachineResponse", "_OBJC_CLASS_$_ICBGTaskScheduler", "_OBJC_CLASS_$_ICBook", "_OBJC_CLASS_$_ICBuyProductRequest",
	"_OBJC_CLASS_$_ICClientInfo", "_OBJC_CLASS_$_ICCloudAddReferral", "_OBJC_CLASS_$_ICCloudAvailabilityController", "_OBJC_CLASS_$_ICCloudClient",
	"_OBJC_CLASS_$_ICCloudClientAvailabilityService", "_OBJC_CLASS_$_ICCloudClientCollaborationEditParams",
	"_OBJC_CLASS_$_ICCloudContentTasteRequestListener", "_OBJC_CLASS_$_ICCloudItemIDList", "_OBJC_CLASS_$_ICCloudServiceStatusMonitor",
	"_OBJC_CLASS_$_ICCloudServiceStatusRemoteMonitoring", "_OBJC_CLASS_$_ICConnectionConfiguration", "_OBJC_CLASS_$_ICContentKeyNonceRequest",
	"_OBJC_CLASS_$_ICContentKeyNonceResponse", "_OBJC_CLASS_$_ICContentKeySession", "_OBJC_CLASS_$_ICContentKeyStoreEntry", "_OBJC_CLASS_$_ICDefaults",
	"_OBJC_CLASS_$_ICDelegateAccountStore", "_OBJC_CLASS_$_ICDelegateAccountStoreOptions", "_OBJC_CLASS_$_ICDelegateAccountStoreReader",
	"_OBJC_CLASS_$_ICDelegateAccountStoreSQLWriter", "_OBJC_CLASS_$_ICDelegateAccountStoreSchema", "_OBJC_CLASS_$_ICDelegateAccountStoreServiceListener",
	"_OBJC_CLASS_$_ICDelegateToken", "_OBJC_CLASS_$_ICDelegationConsumerService", "_OBJC_CLASS_$_ICDelegationConsumerServiceRequest",
	"_OBJC_CLASS_$_ICDelegationProviderService", "_OBJC_CLASS_$_ICDelegationProviderServiceAssertion", "_OBJC_CLASS_$_ICDeveloperTokenDefaultProvider",
	"_OBJC_CLASS_$_ICDeveloperTokenFetchRequest", "_OBJC_CLASS_$_ICDeviceInfo", "_OBJC_CLASS_$_ICDeviceSetupStatusMonitor", "_OBJC_CLASS_$_ICDispatchOnce",
	"_OBJC_CLASS_$_ICEnvironmentMonitor", "_OBJC_CLASS_$_ICFileContentKeyStore", "_OBJC_CLASS_$_ICHTTPArchive", "_OBJC_CLASS_$_ICHTTPCookieStore",
	"_OBJC_CLASS_$_ICHomeManager", "_OBJC_CLASS_$_ICIAMApplicationBadge", "_OBJC_CLASS_$_ICIAMApplicationMessage",
	"_OBJC_CLASS_$_ICIAMApplicationMessageSyncCommand", "_OBJC_CLASS_$_ICIAMApplicationMessageSyncResponse", "_OBJC_CLASS_$_ICIAMImage",
	"_OBJC_CLASS_$_ICIAMImpressionNode", "_OBJC_CLASS_$_ICIAMLocalNotification", "_OBJC_CLASS_$_ICIAMLogEventRequest",
	"_OBJC_CLASS_$_ICIAMLogEventResponse", "_OBJC_CLASS_$_ICIAMMessageAction", "_OBJC_CLASS_$_ICIAMMessageContent",
	"_OBJC_CLASS_$_ICIAMMessagePresentationTrigger", "_OBJC_CLASS_$_ICIAMMessageRule", "_OBJC_CLASS_$_ICIAMMetricEvent", "_OBJC_CLASS_$_ICIAMParameter",
	"_OBJC_CLASS_$_ICIAMSerialCheckRequest", "_OBJC_CLASS_$_ICIAMSerialCheckResponse", "_OBJC_CLASS_$_ICIAMSynchronizeMessagesRequest",
	"_OBJC_CLASS_$_ICIAMSynchronizeMessagesResponse", "_OBJC_CLASS_$_ICIAMTriggerCondition", "_OBJC_CLASS_$_ICInAppMessageEntry",
	"_OBJC_CLASS_$_ICInAppMessageEventEntry", "_OBJC_CLASS_$_ICInAppMessageManager", "_OBJC_CLASS_$_ICInAppMessageMetadataEntry",
	"_OBJC_CLASS_$_ICInAppMessageStore", "_OBJC_CLASS_$_ICInAppMessageSyncRequest", "_OBJC_CLASS_$_ICInAppMessageUserNotificationCoordinator",
	"_OBJC_CLASS_$_ICJSSign", "_OBJC_CLASS_$_ICJSSignConfiguration", "_OBJC_CLASS_$_ICKeyedSharedInstanceManager",
	"_OBJC_CLASS_$_ICLibraryAuthServiceBulkClientTokenRequest", "_OBJC_CLASS_$_ICLibraryAuthServiceBulkClientTokenResponse",
	"_OBJC_CLASS_$_ICLibraryAuthServiceClientTokenIdentifier", "_OBJC_CLASS_$_ICLibraryAuthServiceClientTokenProvider",
	"_OBJC_CLASS_$_ICLibraryAuthServiceClientTokenRequest", "_OBJC_CLASS_$_ICLibraryAuthServiceClientTokenResponse",
	"_OBJC_CLASS_$_ICLibraryAuthServiceClientTokenResult", "_OBJC_CLASS_$_ICLibraryAuthServiceClientTokenStatus",
	"_OBJC_CLASS_$_ICLightweightMusicSubscriptionStatus", "_OBJC_CLASS_$_ICLightweightMusicSubscriptionStatusRequest",
	"_OBJC_CLASS_$_ICRemoteRequestOperation", "_OBJC_CLASS_$_ICRequestOperation", "_OBJC_CLASS_$_ICURLSession",
	"_OBJC_CLASS_$_ICUserVerificationOperation", "_OBJC_METACLASS_$_ICACAccountVerificationOperation", "_OBJC_METACLASS_$_ICADIProvisionSession",
	"_OBJC_METACLASS_$_ICADIUtilities", "_OBJC_METACLASS_$_ICAMSBagAdapter", "_OBJC_METACLASS_$_ICAVAssetDownloadURLSession",
	"_OBJC_METACLASS_$_ICAddToWishListRequest", "_OBJC_METACLASS_$_ICAddToWishListResponse", "_OBJC_METACLASS_$_ICAgeVerificationManager",
	"_OBJC_METACLASS_$_ICAgeVerificationState", "_OBJC_METACLASS_$_ICAgeVerifier", "_OBJC_METACLASS_$_ICAsyncBlockOperation",
	"_OBJC_METACLASS_$_ICAsyncOperation", "_OBJC_METACLASS_$_ICAuthServiceClientTokenProviderDebugConfiguration",
	"_OBJC_METACLASS_$_ICAuthorizeMachineRequest", "_OBJC_METACLASS_$_ICAuthorizeMachineResponse", "_OBJC_METACLASS_$_ICBGTaskScheduler",
	"_OBJC_METACLASS_$_ICBook", "_OBJC_METACLASS_$_ICBuyProductRequest", "_OBJC_METACLASS_$_ICClientInfo", "_OBJC_METACLASS_$_ICCloudAddReferral",
	"_OBJC_METACLASS_$_ICCloudAvailabilityController", "_OBJC_METACLASS_$_ICCloudClient", "_OBJC_METACLASS_$_ICCloudClientAvailabilityService",
	"_OBJC_METACLASS_$_ICCloudClientCollaborationEditParams", "_OBJC_METACLASS_$_ICCloudContentTasteRequestListener",
	"_OBJC_METACLASS_$_ICCloudItemIDList", "_OBJC_METACLASS_$_ICCloudServiceStatusMonitor", "_OBJC_METACLASS_$_ICCloudServiceStatusRemoteMonitoring",
	"_OBJC_METACLASS_$_ICConnectionConfiguration", "_OBJC_METACLASS_$_ICContentKeyNonceRequest", "_OBJC_METACLASS_$_ICContentKeyNonceResponse",
	"_OBJC_METACLASS_$_ICContentKeySession", "_OBJC_METACLASS_$_ICContentKeyStoreEntry", "_OBJC_METACLASS_$_ICDefaults",
	"_OBJC_METACLASS_$_ICDelegateAccountStore", "_OBJC_METACLASS_$_ICDelegateAccountStoreOptions", "_OBJC_METACLASS_$_ICDelegateAccountStoreReader",
	"_OBJC_METACLASS_$_ICDelegateAccountStoreSQLWriter", "_OBJC_METACLASS_$_ICDelegateAccountStoreSchema",
	"_OBJC_METACLASS_$_ICDelegateAccountStoreServiceListener", "_OBJC_METACLASS_$_ICDelegateToken", "_OBJC_METACLASS_$_ICDelegationConsumerService",
	"_OBJC_METACLASS_$_ICDelegationConsumerServiceRequest", "_OBJC_METACLASS_$_ICDelegationProviderService",
	"_OBJC_METACLASS_$_ICDelegationProviderServiceAssertion", "_OBJC_METACLASS_$_ICDeveloperTokenDefaultProvider",
	"_OBJC_METACLASS_$_ICDeveloperTokenFetchRequest", "_OBJC_METACLASS_$_ICDeviceInfo", "_OBJC_METACLASS_$_ICDeviceSetupStatusMonitor",
	"_OBJC_METACLASS_$_ICDispatchOnce", "_OBJC_METACLASS_$_ICEnvironmentMonitor", "_OBJC_METACLASS_$_ICFileContentKeyStore",
	"_OBJC_METACLASS_$_ICHTTPArchive", "_OBJC_METACLASS_$_ICHTTPCookieStore", "_OBJC_METACLASS_$_ICHomeManager", "_OBJC_METACLASS_$_ICIAMApplicationBadge",
	"_OBJC_METACLASS_$_ICIAMApplicationMessage", "_OBJC_METACLASS_$_ICIAMApplicationMessageSyncCommand",
	"_OBJC_METACLASS_$_ICIAMApplicationMessageSyncResponse", "_OBJC_METACLASS_$_ICIAMImage", "_OBJC_METACLASS_$_ICIAMImpressionNode",
	"_OBJC_METACLASS_$_ICIAMLocalNotification", "_OBJC_METACLASS_$_ICIAMLogEventRequest", "_OBJC_METACLASS_$_ICIAMLogEventResponse",
	"_OBJC_METACLASS_$_ICIAMMessageAction", "_OBJC_METACLASS_$_ICIAMMessageContent", "_OBJC_METACLASS_$_ICIAMMessagePresentationTrigger",
	"_OBJC_METACLASS_$_ICIAMMessageRule", "_OBJC_METACLASS_$_ICIAMMetricEvent", "_OBJC_METACLASS_$_ICIAMParameter",
	"_OBJC_METACLASS_$_ICIAMSerialCheckRequest", "_OBJC_METACLASS_$_ICIAMSerialCheckResponse", "_OBJC_METACLASS_$_ICIAMSynchronizeMessagesRequest",
	"_OBJC_METACLASS_$_ICIAMSynchronizeMessagesResponse", "_OBJC_METACLASS_$_ICIAMTriggerCondition", "_OBJC_METACLASS_$_ICInAppMessageEntry",
	"_OBJC_METACLASS_$_ICInAppMessageEventEntry", "_OBJC_METACLASS_$_ICInAppMessageManager", "_OBJC_METACLASS_$_ICInAppMessageMetadataEntry",
	"_OBJC_METACLASS_$_ICInAppMessageStore", "_OBJC_METACLASS_$_ICInAppMessageSyncRequest", "_OBJC_METACLASS_$_ICInAppMessageUserNotificationCoordinator",
	"_OBJC_METACLASS_$_ICJSSign", "_OBJC_METACLASS_$_ICJSSignConfiguration", "_OBJC_METACLASS_$_ICKeyedSharedInstanceManager",
	"_OBJC_METACLASS_$_ICLibraryAuthServiceBulkClientTokenRequest", "_OBJC_METACLASS_$_ICLibraryAuthServiceBulkClientTokenResponse",
	"_OBJC_METACLASS_$_ICLibraryAuthServiceClientTokenIdentifier", "_OBJC_METACLASS_$_ICLibraryAuthServiceClientTokenProvider",
	"_OBJC_METACLASS_$_ICLibraryAuthServiceClientTokenRequest", "_OBJC_METACLASS_$_ICLibraryAuthServiceClientTokenResponse",
	"_OBJC_METACLASS_$_ICLibraryAuthServiceClientTokenResult", "_OBJC_METACLASS_$_ICLibraryAuthServiceClientTokenStatus",
	"_OBJC_METACLASS_$_ICLightweightMusicSubscriptionStatus", "_OBJC_METACLASS_$_ICLightweightMusicSubscriptionStatusRequest",
	"_OBJC_METACLASS_$_ICRemoteRequestOperation", "_OBJC_METACLASS_$_ICRequestOperation", "_OBJC_METACLASS_$_ICURLSession",
	"_OBJC_METACLASS_$_ICUserVerificationOperation",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kClassCount = 99,
};

static int ends_with(const char *s, const char *suf) {
	size_t n = s ? strlen(s) : 0, m = suf ? strlen(suf) : 0;
	return s && suf && n >= m && strcmp(s + (n - m), suf) == 0;
}
static int cmp_strp(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

static int dylib_name(const struct load_command *lc, const char **out)
{
	if (lc->cmdsize < sizeof(struct dylib_command)) return -1;
	uint32_t noff = ((const struct dylib_command *)lc)->dylib.name.offset;
	if (noff < sizeof(struct dylib_command) || noff >= lc->cmdsize) return -1;
	const char *name = (const char *)lc + noff;
	if (!memchr(name, '\0', (size_t)(lc->cmdsize - noff))) return -1;
	*out = name;
	return 0;
}

static int select_slice(const uint8_t *buf, size_t sz, const struct mach_header_64 *loaded,
                        const uint8_t **out_base, size_t *out_sz)
{
	if (sz < sizeof(struct mach_header_64)) return -1;
	uint32_t magic; memcpy(&magic, buf, sizeof(magic));
	if (magic == MH_MAGIC_64) {
		if ((((const struct mach_header_64 *)buf)->cputype & CPU_ARCH_ABI64) == 0) return -1;
		*out_base = buf; *out_sz = sz; return 0;
	}
	if (magic != FAT_CIGAM || sz < sizeof(struct fat_header)) return -1;
	uint32_t nfat = OSSwapBigToHostInt32(((const struct fat_header *)buf)->nfat_arch);
	if (nfat > (sz - sizeof(struct fat_header)) / sizeof(struct fat_arch)) return -1;
	const struct fat_arch *fa = (const struct fat_arch *)(buf + sizeof(struct fat_header));
	int found = 0;
	for (uint32_t i = 0; i < nfat; ++i) {
		cpu_type_t ct = (cpu_type_t)OSSwapBigToHostInt32(fa[i].cputype);
		cpu_subtype_t cs = (cpu_subtype_t)OSSwapBigToHostInt32(fa[i].cpusubtype);
		if ((ct & CPU_ARCH_ABI64) == 0) { fprintf(stderr, "FAIL fat: non-64-bit slice\n"); return -1; }
		if (ct == loaded->cputype && (cs & ~CPU_SUBTYPE_MASK) == (loaded->cpusubtype & ~CPU_SUBTYPE_MASK)) {
			uint32_t off = OSSwapBigToHostInt32(fa[i].offset), ssz = OSSwapBigToHostInt32(fa[i].size);
			if (off > sz || ssz > sz - off || ssz < sizeof(struct mach_header_64)) return -1;
			*out_base = buf + off; *out_sz = ssz; found = 1;
		}
	}
	return found ? 0 : -1;
}

static int is_adhoc_sig(const uint8_t *base, size_t sz, uint32_t off, uint32_t dsz)
{
	if (off > sz || dsz > sz - off || dsz < 12) return 0;
	const uint8_t *sb = base + off;
	uint32_t magic, len, cnt;
	memcpy(&magic, sb, 4); memcpy(&len, sb + 4, 4); memcpy(&cnt, sb + 8, 4);
	magic = OSSwapBigToHostInt32(magic); len = OSSwapBigToHostInt32(len); cnt = OSSwapBigToHostInt32(cnt);
	if (magic != 0xfade0cc0U || len < 12 || len > dsz || cnt > (len - 12) / 8) return 0;
	for (uint32_t i = 0; i < cnt; ++i) {
		uint32_t btype, boff;
		memcpy(&btype, sb + 12 + i * 8, 4); memcpy(&boff, sb + 16 + i * 8, 4);
		btype = OSSwapBigToHostInt32(btype); boff = OSSwapBigToHostInt32(boff);
		if (btype != 0 || boff > len || len - boff < 16) continue;
		uint32_t cm, cl, cf;
		memcpy(&cm, sb + boff, 4); memcpy(&cl, sb + boff + 4, 4); memcpy(&cf, sb + boff + 12, 4);
		cm = OSSwapBigToHostInt32(cm); cl = OSSwapBigToHostInt32(cl); cf = OSSwapBigToHostInt32(cf);
		return cm == 0xfade0c02U && cl >= 16 && cl <= len - boff && (cf & 0x2U) != 0;
	}
	return 0;
}

static int check_macho(const uint8_t *base, size_t sz)
{
	const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
	if (sz < sizeof(*mh) || mh->magic != MH_MAGIC_64 || mh->sizeofcmds > sz - sizeof(*mh)) { fprintf(stderr, "FAIL macho: header\n"); return 1; }
	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, sym_n = 0, dysym_n = 0, csig_n = 0, csig_ok = 0;
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, has_ext = 0, nextdef = 0;
	struct symtab_command st = {0};
	const uint8_t *cmds = base + sizeof(*mh);
	int f = 0;
	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (mh->sizeofcmds - off < sizeof(struct load_command)) { fprintf(stderr, "FAIL macho: trunc lc\n"); return f + 1; }
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) { fprintf(stderr, "FAIL macho: bad cmdsize\n"); return f + 1; }
		if (lc->cmd == LC_ID_DYLIB) {
			++id_n; const char *nm = NULL;
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dylib_name(lc, &nm) != 0 || !ends_with(nm, kTail) ||
			    dc->dylib.compatibility_version != kCompatVer || dc->dylib.current_version != kCurVer) { fprintf(stderr, "FAIL macho: bad LC_ID_DYLIB\n"); ++f; }
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB || lc->cmd == LC_REEXPORT_DYLIB ||
		           lc->cmd == LC_LOAD_UPWARD_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
			const char *nm = NULL;
			if (dylib_name(lc, &nm) != 0) { fprintf(stderr, "FAIL macho: bad dylib name\n"); ++f; }
			else if (lc->cmd != LC_LOAD_DYLIB) { fprintf(stderr, "FAIL macho: non-LOAD dep %s\n", nm); ++extra_n; }
			else {
				++load_n;
				if (ends_with(nm, "/libSystem.B.dylib") || strcmp(nm, "libSystem.B.dylib") == 0) ++has_sys;
				else if (ends_with(nm, "/libobjc.A.dylib") || strcmp(nm, "libobjc.A.dylib") == 0) ++has_objc;
				else if (strstr(nm, "/Foundation.framework/") && ends_with(nm, "/Foundation")) ++has_fnd;
				else if (strstr(nm, "/ProtocolBuffer.framework/") && ends_with(nm, "/ProtocolBuffer")) ++has_ext;
				else { fprintf(stderr, "FAIL macho: unexpected dep %s\n", nm); ++f; }
			}
		} else if (lc->cmd == LC_SYMTAB && lc->cmdsize >= sizeof(st)) { ++sym_n; memcpy(&st, lc, sizeof(st)); }
		else if (lc->cmd == LC_DYSYMTAB && lc->cmdsize >= sizeof(struct dysymtab_command)) { ++dysym_n; nextdef = ((const struct dysymtab_command *)lc)->nextdefsym; }
		else if (lc->cmd == LC_CODE_SIGNATURE) {
			++csig_n;
			if (lc->cmdsize >= sizeof(struct linkedit_data_command)) {
				const struct linkedit_data_command *cs = (const struct linkedit_data_command *)lc;
				if (is_adhoc_sig(base, sz, cs->dataoff, cs->datasize)) ++csig_ok;
			}
		}
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 4 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || has_ext != 1 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, has_ext, extra_n, nextdef, csig_ok, csig_n);
		return f + 1;
	}
	if (st.symoff > sz || st.nsyms > (sz - st.symoff) / sizeof(struct nlist_64) ||
	    st.stroff > sz || st.strsize > sz - st.stroff) { fprintf(stderr, "FAIL symtab bounds\n"); return f + 1; }
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st.symoff);
	const char *strtab = (const char *)(base + st.stroff);
	const char *found[kExpectedCount + 1]; int count = 0;
	for (uint32_t i = 0; i < st.nsyms; ++i) {
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		uint32_t sx = syms[i].n_un.n_strx;
		if (sx >= st.strsize || !memchr(strtab + sx, '\0', st.strsize - sx)) { fprintf(stderr, "FAIL strx\n"); return f + 1; }
		const char *nm = strtab + sx;
		if (strstr(nm, "_OBJC_IVAR_")) { fprintf(stderr, "FAIL ivar leak %s\n", nm); ++f; }
		if (count < kExpectedCount + 1) found[count] = nm;
		++count;
	}
	if (count != kExpectedCount) { fprintf(stderr, "FAIL export count=%d\n", count); return f + 1; }
	qsort(found, (size_t)count, sizeof(found[0]), cmp_strp);
	for (int i = 0; i < kExpectedCount; ++i)
		if (strcmp(found[i], kExpectedSyms[i]) != 0) { fprintf(stderr, "FAIL exp[%d]=%s\n", i, found[i]); ++f; }
	return f;
}

static int check_sym_owner(const void *addr, const void *fbase, const char *sym)
{
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!addr || dladdr(addr, &di) == 0 || di.dli_fbase != fbase || di.dli_saddr != addr ||
	    !di.dli_sname || strcmp(di.dli_sname, sym) != 0) { fprintf(stderr, "FAIL dladdr %s\n", sym); return 1; }
	return 0;
}

// The classes that do not derive from NSObject directly.
static const struct { const char *name; const char *super; } kSupers[] = {
	{"ICACAccountVerificationOperation", "ICUserVerificationOperation"},
	{"ICAVAssetDownloadURLSession", "ICURLSession"},
	{"ICAddToWishListRequest", "ICRequestOperation"},
	{"ICAsyncBlockOperation", "ICAsyncOperation"},
	{"ICAsyncOperation", "NSOperation"},
	{"ICBuyProductRequest", "ICRequestOperation"},
	{"ICContentKeyNonceRequest", "ICRequestOperation"},
	{"ICDeveloperTokenFetchRequest", "ICRemoteRequestOperation"},
	{"ICIAMApplicationBadge", "PBCodable"},
	{"ICIAMApplicationMessage", "PBCodable"},
	{"ICIAMApplicationMessageSyncCommand", "PBCodable"},
	{"ICIAMApplicationMessageSyncResponse", "PBCodable"},
	{"ICIAMImage", "PBCodable"},
	{"ICIAMImpressionNode", "PBCodable"},
	{"ICIAMLocalNotification", "PBCodable"},
	{"ICIAMLogEventRequest", "PBRequest"},
	{"ICIAMLogEventResponse", "PBCodable"},
	{"ICIAMMessageAction", "PBCodable"},
	{"ICIAMMessageContent", "PBCodable"},
	{"ICIAMMessagePresentationTrigger", "PBCodable"},
	{"ICIAMMessageRule", "PBCodable"},
	{"ICIAMMetricEvent", "PBCodable"},
	{"ICIAMParameter", "PBCodable"},
	{"ICIAMSerialCheckRequest", "PBRequest"},
	{"ICIAMSerialCheckResponse", "PBCodable"},
	{"ICIAMSynchronizeMessagesRequest", "PBRequest"},
	{"ICIAMSynchronizeMessagesResponse", "PBCodable"},
	{"ICIAMTriggerCondition", "PBCodable"},
	{"ICInAppMessageSyncRequest", "ICRequestOperation"},
	{"ICLibraryAuthServiceBulkClientTokenRequest", "ICRequestOperation"},
	{"ICLibraryAuthServiceClientTokenRequest", "ICRequestOperation"},
	{"ICLightweightMusicSubscriptionStatusRequest", "ICRequestOperation"},
	{"ICRemoteRequestOperation", "ICRequestOperation"},
	{"ICRequestOperation", "ICAsyncOperation"},
	{"ICUserVerificationOperation", "ICAsyncOperation"},
};

static int check_class(void *h, const void *fbase, const char *name)
{
	Class cls = objc_getClass(name);
	const char *super = "NSObject";
	for (size_t i = 0; i < sizeof(kSupers) / sizeof(kSupers[0]); ++i)
		if (strcmp(kSupers[i].name, name) == 0) super = kSupers[i].super;
	if (!cls || NSClassFromString([NSString stringWithUTF8String:name]) != cls ||
	    !class_getSuperclass(cls) || strcmp(class_getName(class_getSuperclass(cls)), super) != 0) { fprintf(stderr, "FAIL class %s\n", name); return 1; }
	char csym[128], msym[128];
	snprintf(csym, sizeof(csym), "OBJC_CLASS_$_%s", name); snprintf(msym, sizeof(msym), "OBJC_METACLASS_$_%s", name);
	void *cp = dlsym(h, csym), *mp = dlsym(h, msym);
	int f = check_sym_owner(cp, fbase, csym) + check_sym_owner(mp, fbase, msym);
	if ((Class)cp != cls || (Class)mp != object_getClass(cls)) { fprintf(stderr, "FAIL class sym mismatch %s\n", name); ++f; }
	unsigned int ivc = 0; Ivar *iv = class_copyIvarList(cls, &ivc); free(iv);
	if (ivc != 0) { fprintf(stderr, "FAIL ivars %s=%u\n", name, ivc); ++f; }
	id inst = [[cls alloc] init];
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	[inst release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		const char *path = NULL; const struct mach_header_64 *hdr = NULL;
		for (uint32_t i = 0; i < _dyld_image_count(); ++i) {
			const char *nm = _dyld_get_image_name(i);
			if (ends_with(nm, kTail)) { path = nm; hdr = (const struct mach_header_64 *)_dyld_get_image_header(i); break; }
		}
		if (!path || !hdr) { fprintf(stderr, "FAIL image not loaded\n"); return 1; }
		int fd = open(path, O_RDONLY); struct stat st;
		if (fd < 0 || fstat(fd, &st) != 0 || st.st_size <= 0) { if (fd >= 0) close(fd); fprintf(stderr, "FAIL open\n"); return 1; }
		size_t fsz = (size_t)st.st_size; uint8_t *buf = malloc(fsz);
		if (!buf || pread(fd, buf, fsz, 0) != (ssize_t)fsz) { free(buf); close(fd); fprintf(stderr, "FAIL read\n"); return 1; }
		close(fd);
		const uint8_t *sb = NULL; size_t ss = 0;
		int f = select_slice(buf, fsz, hdr, &sb, &ss) == 0 ? check_macho(sb, ss) : 1;
		free(buf);
		(void)dlerror();
		void *h = dlopen(path, RTLD_LAZY | RTLD_NOLOAD);
		if (!h || dlerror()) { fprintf(stderr, "FAIL dlopen\n"); return 1; }
		for (int i = 0; i < kExpectedCount; ++i) f += check_sym_owner(dlsym(h, kExpectedSyms[i] + 1), hdr, kExpectedSyms[i] + 1);
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL itunescloud_test: %d\n", f); return 1; }
		printf("PASS: itunescloud_test\n");
		return 0;
	}
}
