// CFLAGS: -fno-objc-arc -Isrc/private-frameworks/ToneLibrary/include -framework Foundation -F/System/Library/PrivateFrameworks -framework ToneLibrary -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the Darling forwarding-stub contract for ToneLibrary.framework (MRC, Rung 6).
   NOT VERIFIED: real macOS ToneLibrary.framework behavior, runtime semantics, method
   signatures, ivar layouts, enum values, kSystemSoundID_* exact C type/width/signedness,
   the 15 unprobed C/data export signatures/kinds, audio playback, haptics, notifications,
   preferences, and XPC daemon IPC are NOT VERIFIED. */

#if !defined(__LP64__)
#error "tonelibrary.m requires an LP64 (64-bit) target"
#endif

#import <ToneLibrary/ToneLibrary.h>
#include <dlfcn.h>
#include <errno.h>
#include <mach-o/loader.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "tonelibrary.m must be compiled with MRC (-fno-objc-arc)"
#endif

static int dup2_eintr(int oldfd, int newfd)
{
	int rc;
	do { rc = dup2(oldfd, newfd); } while (rc < 0 && errno == EINTR);
	return rc;
}

static int ends_with(const char *s, const char *suffix)
{
	size_t sl = s ? strlen(s) : 0, xl = strlen(suffix);
	return sl >= xl && strcmp(s + sl - xl, suffix) == 0;
}

static int cap_begin(int *sfd, int pfd[2])
{
	*sfd = -1; pfd[0] = pfd[1] = -1;
	if (fflush(stderr) != 0) return -1;
	*sfd = dup(STDERR_FILENO);
	if (*sfd < 0 || pipe(pfd) != 0 || dup2_eintr(pfd[1], STDERR_FILENO) < 0) {
		if (pfd[0] >= 0) { close(pfd[0]); pfd[0] = -1; }
		if (pfd[1] >= 0) { close(pfd[1]); pfd[1] = -1; }
		if (*sfd >= 0) { close(*sfd); *sfd = -1; }
		return -1;
	}
	close(pfd[1]); pfd[1] = -1;
	return 0;
}

static int cap_end(int *sfd, int pfd[2], char *buf, size_t bsz)
{
	int rc = 0;
	size_t used = 0;
	fflush(stderr);
	if (*sfd >= 0) { if (dup2_eintr(*sfd, STDERR_FILENO) < 0) rc = -1; close(*sfd); *sfd = -1; }
	if (pfd[1] >= 0) { close(pfd[1]); pfd[1] = -1; }
	if (pfd[0] >= 0) {
		while (buf && rc == 0 && used + 1 < bsz) {
			ssize_t n = read(pfd[0], buf + used, bsz - 1 - used);
			if (n < 0 && errno == EINTR) continue;
			if (n < 0) { rc = -1; break; }
			if (n == 0) break;
			used += (size_t)n;
		}
		close(pfd[0]); pfd[0] = -1;
	}
	if (buf && bsz > 0) buf[used] = '\0';
	return rc;
}

static int same_img(const void *addr, const void *base, const char *sym)
{
	Dl_info di;
	memset(&di, 0, sizeof(di));
	return addr != NULL && dladdr(addr, &di) != 0 && di.dli_fbase == base &&
	       di.dli_sname != NULL && strcmp(di.dli_sname, sym) == 0;
}

static int check_macho_metadata(const void *fbase)
{
	const struct mach_header_64 *mh = (const struct mach_header_64 *)fbase;
	if (!mh || mh->magic != MH_MAGIC_64) { printf("FAIL macho magic\n"); return 1; }
	const uint8_t *cmds = (const uint8_t *)(mh + 1);
	uint32_t off = 0;
	int dysym = 0, sig = 0, has_id = 0, deps = 0, sys = 0, objc = 0, fnd = 0, cf = 0, bad = 0;
	uint32_t nextdef = 0;
	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (off > mh->sizeofcmds || mh->sizeofcmds - off < sizeof(struct load_command)) {
			printf("FAIL macho load command table truncated\n");
			return 1;
		}
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) {
			printf("FAIL macho cmdsize overflow\n");
			return 1;
		}
		if (lc->cmd == LC_DYSYMTAB && lc->cmdsize >= sizeof(struct dysymtab_command)) {
			nextdef = ((const struct dysymtab_command *)lc)->nextdefsym;
			++dysym;
		} else if (lc->cmd == LC_CODE_SIGNATURE) {
			sig = 1;
		} else if (lc->cmd == LC_ID_DYLIB) {
			if (has_id) { printf("FAIL macho duplicate LC_ID_DYLIB\n"); ++bad; }
			if (lc->cmdsize < sizeof(struct dylib_command)) { printf("FAIL macho id cmd\n"); return 1; }
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dc->dylib.name.offset >= lc->cmdsize) { printf("FAIL macho id offset\n"); return 1; }
			const char *id_nm = (const char *)dc + dc->dylib.name.offset;
			size_t maxl = lc->cmdsize - dc->dylib.name.offset;
			if (strnlen(id_nm, maxl) == maxl) { printf("FAIL macho id unterminated\n"); return 1; }
			if (!ends_with(id_nm, "/ToneLibrary.framework/Versions/A/ToneLibrary")) {
				printf("FAIL macho id name %s\n", id_nm);
				++bad;
			}
			if (dc->dylib.compatibility_version != 0x00010000U || dc->dylib.current_version != 0x00010000U) {
				printf("FAIL macho version %#x/%#x\n", dc->dylib.compatibility_version, dc->dylib.current_version);
				++bad;
			}
			++has_id;
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB ||
			   lc->cmd == LC_REEXPORT_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB ||
			   lc->cmd == LC_LOAD_UPWARD_DYLIB) {
			if (lc->cmdsize < sizeof(struct dylib_command)) { printf("FAIL macho dylib cmd\n"); return 1; }
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dc->dylib.name.offset >= lc->cmdsize) { printf("FAIL macho dylib offset\n"); return 1; }
			const char *nm = (const char *)dc + dc->dylib.name.offset;
			size_t maxl = lc->cmdsize - dc->dylib.name.offset;
			if (strnlen(nm, maxl) == maxl) { printf("FAIL macho dylib unterminated\n"); return 1; }
			++deps;
			if (ends_with(nm, "/libSystem.B.dylib")) ++sys;
			else if (ends_with(nm, "/libobjc.A.dylib")) ++objc;
			else if (strstr(nm, "/Foundation.framework/")) ++fnd;
			else if (strstr(nm, "/CoreFoundation.framework/")) ++cf;
			else { printf("FAIL macho unexpected dep %s\n", nm); ++bad; }
		}
		off += lc->cmdsize;
	}
	if (dysym != 1 || nextdef != 165 || !sig || has_id != 1 || deps != 4 ||
	    sys != 1 || objc != 1 || fnd != 1 || cf != 1 || bad) {
		printf("FAIL macho dysym=%d nextdef=%u sig=%d id=%d deps=%d (%d,%d,%d,%d)\n",
		       dysym, nextdef, sig, has_id, deps, sys, objc, fnd, cf);
		return 1;
	}
	return 0;
}

static int check_str(void *h, const void *base, const char *sym, NSString *const *addr, NSString *exp)
{
	NSString *const *p = (NSString *const *)dlsym(h, sym);
	if (!addr || !*addr || ![*addr isEqualToString:exp] || p != addr || *p != *addr || !same_img(p, base, sym)) {
		printf("FAIL string %s\n", sym);
		return 1;
	}
	return 0;
}

static int check_u32(void *h, const void *base, const char *sym, const uint32_t *addr, uint32_t exp)
{
	const uint32_t *p = (const uint32_t *)dlsym(h, sym);
	if (!addr || p != addr || !same_img(p, base, sym) || *p != exp) {
		printf("FAIL const %s\n", sym);
		return 1;
	}
	return 0;
}

static int check_c_stub(void *h, const void *base, const char *sym, void *(*addr)(void))
{
	void *p = dlsym(h, sym);
	if (!addr || p != (void *)addr || !same_img(p, base, sym)) {
		printf("FAIL stub %s lookup/dladdr\n", sym);
		return 1;
	}
	void *(*fn)(void) = (void *(*)(void))p;
	int f = 0, sfd = -1, pfd[2] = { -1, -1 }, err_after = 0;
	char buf[512];
	void *ret = NULL;
	if (cap_begin(&sfd, pfd) != 0) { printf("FAIL stub %s stderr capture setup\n", sym); return 1; }
	@try {
		errno = EDOM; ret = fn(); err_after = errno;
	} @catch (NSException *e) {
		printf("FAIL stub %s threw %s\n", sym, [[e name] UTF8String]);
		++f;
	} @finally {
		if (cap_end(&sfd, pfd, buf, sizeof(buf)) != 0) { printf("FAIL stub %s cap_end\n", sym); ++f; }
	}
	if (ret != NULL || err_after != EDOM || !strstr(buf, "Stub called:") || !strstr(buf, sym)) {
		printf("FAIL stub %s writable stderr/errno/ret\n", sym);
		++f;
	}
	if (fflush(stderr) != 0) { printf("FAIL stub %s fflush before closed stderr\n", sym); return f + 1; }
	int saved = dup(STDERR_FILENO);
	if (saved < 0) { printf("FAIL stub %s dup stderr\n", sym); return f + 1; }
	void *ret2 = NULL;
	int err2 = 0;
	@try {
		close(STDERR_FILENO); errno = EINVAL; ret2 = fn(); err2 = errno;
	} @catch (NSException *e) {
		printf("FAIL stub %s closed threw %s\n", sym, [[e name] UTF8String]);
		++f;
	} @finally {
		clearerr(stderr);
		if (dup2_eintr(saved, STDERR_FILENO) < 0) { printf("FAIL stub %s restore stderr\n", sym); ++f; }
		close(saved);
	}
	if (ret2 != NULL || err2 != EINVAL) { printf("FAIL stub %s closed stderr errno=%d\n", sym, err2); ++f; }
	return f;
}

static int sig_eq(NSMethodSignature *a, NSMethodSignature *b)
{
	if (!a || !b || [a numberOfArguments] != [b numberOfArguments]) return 0;
	if (strcmp([a methodReturnType], [b methodReturnType]) != 0) return 0;
	for (NSUInteger i = 0; i < [a numberOfArguments]; ++i)
		if (strcmp([a getArgumentTypeAtIndex:i], [b getArgumentTypeAtIndex:i]) != 0) return 0;
	return 1;
}

static int check_cls(void *h, const void *base, Class cls, NSString *name)
{
	int f = 0, sfd = -1, pfd[2] = { -1, -1 };
	const char *cn = [name UTF8String];
	char cs[128], ms[128], buf[2048];
	snprintf(cs, sizeof(cs), "OBJC_CLASS_$_%s", cn);
	snprintf(ms, sizeof(ms), "OBJC_METACLASS_$_%s", cn);
	void *cp = dlsym(h, cs), *mp = dlsym(h, ms);
	if (!cls || NSClassFromString(name) != cls || objc_getClass(cn) != cls ||
	    (Class)cp != cls || !same_img(cp, base, cs) ||
	    (Class)mp != object_getClass(cls) || !same_img(mp, base, ms) ||
	    class_getSuperclass(cls) != [NSObject class]) {
		printf("FAIL class %s lookup/dladdr/super\n", cn);
		return 1;
	}
	unsigned int ic = 0;
	free(class_copyIvarList(cls, &ic));
	if (ic != 0) { printf("FAIL class %s ivar_count=%u\n", cn, ic); ++f; }
	id base_obj = [[NSObject alloc] init], inst = [[cls alloc] init];
	if (!base_obj || !inst) { [base_obj release]; [inst release]; printf("FAIL class %s alloc\n", cn); return f + 1; }
	if (!sig_eq([cls methodSignatureForSelector:@selector(hash)], [NSObject methodSignatureForSelector:@selector(hash)]) ||
	    !sig_eq([cls methodSignatureForSelector:@selector(isEqual:)], [NSObject methodSignatureForSelector:@selector(isEqual:)]) ||
	    !sig_eq([inst methodSignatureForSelector:@selector(hash)], [base_obj methodSignatureForSelector:@selector(hash)]) ||
	    !sig_eq([inst methodSignatureForSelector:@selector(isEqual:)], [base_obj methodSignatureForSelector:@selector(isEqual:)])) {
		printf("FAIL class %s NSObject sig\n", cn);
		++f;
	}
	if (cap_begin(&sfd, pfd) != 0) {
		printf("FAIL class %s NSObject stderr capture setup\n", cn);
		[base_obj release]; [inst release]; return f + 1;
	}
	BOOL eq_self = NO, eq_base = YES;
	@try {
		(void)[inst hash]; eq_self = [inst isEqual:inst]; eq_base = [inst isEqual:base_obj];
	} @catch (NSException *e) {
		printf("FAIL class %s NSObject threw %s\n", cn, [[e name] UTF8String]); ++f;
	} @finally {
		if (cap_end(&sfd, pfd, buf, sizeof(buf)) != 0) { printf("FAIL class %s cap_end\n", cn); ++f; }
	}
	if (!eq_self || eq_base || strstr(buf, "Stub called:") != NULL) { printf("FAIL class %s NSObject behavior\n", cn); ++f; }
	if (cap_begin(&sfd, pfd) != 0) {
		printf("FAIL class %s fwd stderr capture setup\n", cn);
		[base_obj release]; [inst release]; return f + 1;
	}
	id cr = nil, ir = nil;
	@try {
		cr = [cls performSelector:NSSelectorFromString(@"tlProbeUnknownClass")];
		ir = [inst performSelector:NSSelectorFromString(@"tlProbeUnknownInst")];
	} @catch (NSException *e) {
		printf("FAIL class %s fwd threw %s\n", cn, [[e name] UTF8String]); ++f;
	} @finally {
		if (cap_end(&sfd, pfd, buf, sizeof(buf)) != 0) { printf("FAIL class %s fwd cap_end\n", cn); ++f; }
	}
	if (cr != nil || ir != nil || !strstr(buf, "Stub called:") ||
	    !strstr(buf, "tlProbeUnknownClass") || !strstr(buf, "tlProbeUnknownInst")) {
		printf("FAIL class %s forwarding\n", cn);
		++f;
	}
	[base_obj release]; [inst release];
	return f;
}

#define S(x) { #x, &x, @#x }
#define SV(x, v) { #x, &x, v }
#define F(x) { #x, x }
#define C(x) { #x, @#x }

int main(void)
{
	@autoreleasepool {
		int f = 0, total = 0;
		Dl_info fw;
		memset(&fw, 0, sizeof(fw));
		if (dladdr((const void *)&kSystemSoundID_InvalidTone, &fw) == 0 ||
		    !fw.dli_fname || !ends_with(fw.dli_fname, "/ToneLibrary")) {
			printf("FAIL dladdr anchor kSystemSoundID_InvalidTone\n");
			return 1;
		}
		(void)dlerror();
		void *h = dlopen(fw.dli_fname, RTLD_LAZY | RTLD_NOLOAD);
		if (!h || dlerror() != NULL) { printf("FAIL dlopen ToneLibrary\n"); return 1; }
		f += check_macho_metadata(fw.dli_fbase);
		if (dlsym(h, "ToneLibraryVersionNumber") || dlsym(h, "ToneLibraryVersionString")) {
			printf("FAIL unexpected version symbol\n"); ++f;
		}
		static const struct { const char *n; NSString *const *a; NSString *v; } strs[] = {
			S(TLAlertErrorDomain), S(TLAlertTopicActivityFriendsGoalAttained), S(TLAlertTopicActivityGoalAttained),
			S(TLAlertTopicActivityGoalBehind), S(TLAlertTopicAlarmGoToSleep), S(TLAlertTopicAlarmNightstand),
			S(TLAlertTopicAlarmWakeUp), S(TLAlertTopicAppNotificationCriticalAlert), S(TLAlertTopicAppNotificationFirstParty),
			S(TLAlertTopicEmergencyNonInterrupting), S(TLAlertTopicHandwashingReminder), S(TLAlertTopicHandwashingSessionEnd),
			S(TLAlertTopicHandwashingSessionProgressTapHaptics), S(TLAlertTopicHandwashingSessionProgressVibeHaptics),
			S(TLAlertTopicHandwashingSessionStart), S(TLAlertTopicHealthUrgent), S(TLAlertTopicIncomingCallAppNotification),
			S(TLAlertTopicIncomingCallFaceTimeGroupInvitation), S(TLAlertTopicIncomingCallFaceTimeParticipantJoined),
			SV(TLAlertTopicNewMailThreaded, @"com.apple.mobilemail.bulletin-subsection.ThreadNotify"),
			SV(TLAlertTopicNewMailVIP, @"com.apple.mobilemail.bulletin-subsection.VIP"),
			S(TLAlertTopicPassbookGeofence), S(TLAlertTopicPassbookNFCScanComplete), S(TLAlertTopicPhotosNotificationMemory),
			S(TLAlertTopicPhotosNotificationSharingPost), S(TLAlertTopicSOSButtonChordingTimeout), S(TLAlertTopicSOSCountdownPreannounce),
			S(TLAlertTopicSOSCountdownTick), S(TLAlertTopicSOSDialStart), S(TLAlertTopicSleepWakeDetection),
			S(TLAlertTopicSoundRecognitionApplianceNoise), S(TLAlertTopicSoundRecognitionBabyCrying), S(TLAlertTopicSoundRecognitionCarHorn),
			S(TLAlertTopicSoundRecognitionCatMeow), S(TLAlertTopicSoundRecognitionCough), S(TLAlertTopicSoundRecognitionDogBark),
			S(TLAlertTopicSoundRecognitionDoorBell), S(TLAlertTopicSoundRecognitionDoorKnock), S(TLAlertTopicSoundRecognitionFireAlarm),
			S(TLAlertTopicSoundRecognitionPersonShouting), S(TLAlertTopicSoundRecognitionSirenAlarm), S(TLAlertTopicSoundRecognitionSmokeAlarm),
			S(TLAlertTopicSoundRecognitionWaterRunning), S(TLAlertTopicSystemNotificationBackgroundMicUsage),
			S(TLAlertTopicSystemNotificationDoorbell), S(TLAlertTopicSystemNotificationElevationAlert),
			S(TLAlertTopicSystemNotificationFindMyDevice), S(TLAlertTopicSystemNotificationGeneric),
			S(TLAlertTopicSystemNotificationHeadphoneAudioExposure), S(TLAlertTopicTextMessageAcknowledgmentExclamation),
			S(TLAlertTopicTextMessageAcknowledgmentHaHa), S(TLAlertTopicTextMessageAcknowledgmentHeart),
			S(TLAlertTopicTextMessageAcknowledgmentQuestionMark), S(TLAlertTopicTextMessageAcknowledgmentThumbsDown),
			S(TLAlertTopicTextMessageAcknowledgmentThumbsUp), S(TLAlertTopicTextMessageInConversation),
			S(TLAlertTopicWalkieTalkieActiveEnd), S(TLAlertTopicWalkieTalkieActiveStart),
			SV(TLServiceAgentIdentifier, @"com.apple.tonelibraryd"), SV(TLServiceAgentPreferencesDomain, @"com.apple.ToneLibrary"),
			S(TLServiceCommunicationErrorDomain), S(TLServicePersistenceErrorDomain), S(TLServiceValidationErrorDomain),
			SV(TLToneAnalyticsKindAlarmWakeUp, @"alarmWakeUp"), SV(TLToneAnalyticsKindOther, @"otherTone"),
			SV(TLToneAnalyticsKindSystemRingtone, @"system"), SV(TLToneIdentifierNone, @"<none>"),
			S(TLToneImportErrorDomain), S(TLTonePreferencesDidChangeNotification),
			S(_TLAlertOverridePolicyDidChangeNotification), S(_TLAlertTopicClassroomDeemphasized),
			S(_TLAlertTopicIncomingCallDeemphasized), S(_TLToneManagerContentsChangedNotification),
			SV(kToneAlbumKey, @"Album"), SV(kToneArtistKey, @"Artist"), SV(kToneArtworkFileKey, @"Artwork File"),
			SV(kToneDurationKey, @"Total Time"), SV(kToneFileExtensionKey, @"File Extension"), SV(kToneGenreKey, @"Genre"),
			SV(kToneGloballyUniqueIdentifierKey, @"GUID"), SV(kToneMediaKindAlertTone, @"tone"), SV(kToneMediaKindKey, @"Media Kind"),
			SV(kToneMediaKindRingtone, @"ringtone"), SV(kTonePrivateKey, @"Private"), SV(kToneProtectedContentKey, @"Protected Content"),
			SV(kTonePurchasedKey, @"Purchased"), SV(kToneStoreFrontIdentifierKey, @"Store Front ID"),
			SV(kToneStoreItemIdentifierKey, @"Store Item ID"), SV(kToneSyncIdentifierKey, @"PID"), SV(kToneTitleKey, @"Name"),
		};
		for (size_t i = 0; i < sizeof(strs) / sizeof(strs[0]); ++i, ++total)
			f += check_str(h, fw.dli_fbase, strs[i].n, strs[i].a, strs[i].v);
		f += check_u32(h, fw.dli_fbase, "kSystemSoundID_InvalidTone", &kSystemSoundID_InvalidTone, 0xffffffffU); ++total;
		f += check_u32(h, fw.dli_fbase, "kSystemSoundID_NoneTone", &kSystemSoundID_NoneTone, 0U); ++total;
		static const struct { const char *n; void *(*fn)(void); } stubs[] = {
			F(NSStringFromTLAlertPlaybackCompletionType), F(NSStringFromTLAlertTargetDevice), F(NSStringFromTLAlertType),
			F(TLAlertPlaybackCompletionTypeFromString), F(TLAlertTargetDeviceFromString), F(TLAlertTypeFromString),
			F(TLLocalizedFormatString), F(TLLocalizedString), F(TLLogGeneral), F(TLLogPlayback),
			F(TLLogToneManagement), F(TLLogVibrationManagement),
			F(_TLAlertTargetDeviceGetHumanReadableDescription), F(_TLAlertTypeGetHumanReadableDescription),
			F(_TLAlertTypeValidateConsistencyOfEnumeration),
		};
		for (size_t i = 0; i < sizeof(stubs) / sizeof(stubs[0]); ++i, ++total)
			f += check_c_stub(h, fw.dli_fbase, stubs[i].n, stubs[i].fn);
		static const struct { const char *n; NSString *s; } classes[] = {
			C(TLAccessQueue), C(TLAlert), C(TLAlertActivationAssertion), C(TLAlertConfiguration), C(TLAlertContext),
			C(TLAlertController), C(TLAlertPlaybackBeginEvent), C(TLAlertPlaybackCompletionContext), C(TLAlertPlaybackPolicy),
			C(TLAlertQueuePlayerAnalytics), C(TLAlertQueuePlayerController), C(TLAlertQueuePlayerStateDescriptor),
			C(TLAlertStoppingOptions), C(TLAlertSystemSoundContext), C(TLAlertSystemSoundController),
			C(TLAlertSystemSoundPlayTaskDescriptor), C(TLAlertSystemSoundStopTasksDescriptor), C(TLAudioQueue),
			C(TLBacklight), C(TLCapabilitiesManager), C(TLContentProtectionStateObserver),
			C(TLDeemphasizableAlertSystemSoundBeginPlayingContext), C(TLITunesTone), C(TLPreferencesUtilities),
			C(TLSystemApplication), C(TLSystemSound), C(TLSystemTone), C(TLToneManager), C(TLToneStoreDownload),
		};
		for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); ++i, total += 2)
			f += check_cls(h, fw.dli_fbase, NSClassFromString(classes[i].s), classes[i].s);
		if (total != 165) { printf("FAIL total exports=%d exp=165\n", total); ++f; }
		dlclose(h);
		if (f != 0) { printf("FAIL ToneLibrary: %d failure(s)\n", f); return 1; }
		printf("PASS ToneLibrary: 165 exports, 29 classes, 90 strings, 2 consts, 15 stubs ok (Rung 6, NOT macOS semantics)\n");
		return 0;
	}
}
