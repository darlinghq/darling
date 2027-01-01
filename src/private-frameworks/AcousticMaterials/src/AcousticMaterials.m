/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <AcousticMaterials/AcousticMaterials.h>
#import <darling-stub-forwarding.h>
#include <errno.h>
#include <stdio.h>

#if __has_feature(objc_arc)
#error "AcousticMaterials.m must be compiled with MRC (-fno-objc-arc)"
#endif

ACOUSTICMATERIALS_EXPORT NSString * const AMAcousticParameterTypeAbsorption = @"acoustic absorption";
ACOUSTICMATERIALS_EXPORT NSString * const AMAcousticParameterTypeScattering = @"acoustic scattering";
ACOUSTICMATERIALS_EXPORT NSString * const AMAcousticParameterTypeSoundReductionIndex = @"acoustic sound reduction index";
ACOUSTICMATERIALS_EXPORT NSString * const AMErrorDomain = @"com.apple.acousticmaterials.ErrorDomain";
ACOUSTICMATERIALS_EXPORT NSString * const AMSemanticTypeGeoLocation = @"geo location";
ACOUSTICMATERIALS_EXPORT NSString * const AMSemanticTypeObject = @"object";
ACOUSTICMATERIALS_EXPORT NSString * const AMSemanticTypeObjectARMeshClassificationID = @"ARMeshClassification";
ACOUSTICMATERIALS_EXPORT NSString * const AMSemanticTypeObjectAttribute = @"object attribute";
ACOUSTICMATERIALS_EXPORT NSString * const AMSemanticTypeScene = @"scene";
ACOUSTICMATERIALS_EXPORT NSString * const AMSemanticTypeVisualMaterial = @"visual material";
ACOUSTICMATERIALS_EXPORT NSString * const AMSemanticTypeVisualMaterialARMeshMaterialID = @"ARMeshMaterial";
ACOUSTICMATERIALS_EXPORT NSString * const DBIOErrorDomain = @"com.apple.databaseIO.ErrorDomain";

/* GUESS: upstream version symbol values were not probed; standard placeholders. */
ACOUSTICMATERIALS_EXPORT const double AcousticMaterialsVersionNumber = 0.0;
ACOUSTICMATERIALS_EXPORT const unsigned char AcousticMaterialsVersionString[] = { 0 };

static void *am_stub_log(const char *sym)
{
	int saved_errno = errno;
	fprintf(stderr, "AcousticMaterials stub called: %s\n", sym);
	errno = saved_errno;
	return NULL;
}

/* GUESS: exact signatures and return types unknown; _DBIODatabaseValidatedWithoutError kind unconfirmed. */
#define AM_STUB_FN(name) \
	ACOUSTICMATERIALS_EXPORT void *name(void) { return am_stub_log(#name); }

AM_STUB_FN(DBIOCloseDatabase)
AM_STUB_FN(DBIODatabaseValidatedWithoutError)
AM_STUB_FN(DBIOFetchDatabaseResults)
AM_STUB_FN(DBIOFetchDatabaseResultsExt)
AM_STUB_FN(DBIOOpenDatabaseFromURL)
AM_STUB_FN(clampArrayValues)
AM_STUB_FN(decimalValuesFromCSV)
AM_STUB_FN(integerValuesFromCSV)
AM_STUB_FN(valueIsBetween)

/* GUESS: semantic_pair layout and operator== return type unknown; asm alias avoids libc++ dependency. */
ACOUSTICMATERIALS_EXPORT void *am_stub_semantic_pair_eq(void)
{
	return am_stub_log("__ZeqRK13semantic_pairS1_");
}

/* GUESS: exact types, sizes, mutability, pointee layouts, and initial values unknown. */
ACOUSTICMATERIALS_EXPORT void *SemanticsTableCached = NULL;
ACOUSTICMATERIALS_EXPORT void *_dbPtr = NULL;
ACOUSTICMATERIALS_EXPORT void *_defaultMaterial = NULL;
ACOUSTICMATERIALS_EXPORT void *_parameterFilter = NULL;

#define AM_FWD_CLASS(Cls) \
	ACOUSTICMATERIALS_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	+ (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	- (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	@end

AM_FWD_CLASS(AMAbsorption)
AM_FWD_CLASS(AMDatabase)
AM_FWD_CLASS(AMScattering)
AM_FWD_CLASS(AMSoundReductionIndex)
AM_FWD_CLASS(SemanticsTable)
