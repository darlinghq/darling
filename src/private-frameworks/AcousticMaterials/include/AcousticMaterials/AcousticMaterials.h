/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef ACOUSTICMATERIALS_H
#define ACOUSTICMATERIALS_H

#import <Foundation/Foundation.h>

#ifndef ACOUSTICMATERIALS_EXPORT
#define ACOUSTICMATERIALS_EXPORT __attribute__((visibility("default")))
#endif

extern ACOUSTICMATERIALS_EXPORT NSString * const AMAcousticParameterTypeAbsorption;
extern ACOUSTICMATERIALS_EXPORT NSString * const AMAcousticParameterTypeScattering;
extern ACOUSTICMATERIALS_EXPORT NSString * const AMAcousticParameterTypeSoundReductionIndex;
extern ACOUSTICMATERIALS_EXPORT NSString * const AMErrorDomain;
extern ACOUSTICMATERIALS_EXPORT NSString * const AMSemanticTypeGeoLocation;
extern ACOUSTICMATERIALS_EXPORT NSString * const AMSemanticTypeObject;
extern ACOUSTICMATERIALS_EXPORT NSString * const AMSemanticTypeObjectARMeshClassificationID;
extern ACOUSTICMATERIALS_EXPORT NSString * const AMSemanticTypeObjectAttribute;
extern ACOUSTICMATERIALS_EXPORT NSString * const AMSemanticTypeScene;
extern ACOUSTICMATERIALS_EXPORT NSString * const AMSemanticTypeVisualMaterial;
extern ACOUSTICMATERIALS_EXPORT NSString * const AMSemanticTypeVisualMaterialARMeshMaterialID;
extern ACOUSTICMATERIALS_EXPORT NSString * const DBIOErrorDomain;

/* GUESS: upstream version symbol values were not probed; standard placeholders. */
extern ACOUSTICMATERIALS_EXPORT const double AcousticMaterialsVersionNumber;
extern ACOUSTICMATERIALS_EXPORT const unsigned char AcousticMaterialsVersionString[];

/* GUESS: exact C signatures and return types unknown; _DBIODatabaseValidatedWithoutError kind unconfirmed. */
#ifdef __cplusplus
extern "C" {
#endif
extern ACOUSTICMATERIALS_EXPORT void *DBIOCloseDatabase(void);
extern ACOUSTICMATERIALS_EXPORT void *DBIODatabaseValidatedWithoutError(void);
extern ACOUSTICMATERIALS_EXPORT void *DBIOFetchDatabaseResults(void);
extern ACOUSTICMATERIALS_EXPORT void *DBIOFetchDatabaseResultsExt(void);
extern ACOUSTICMATERIALS_EXPORT void *DBIOOpenDatabaseFromURL(void);
extern ACOUSTICMATERIALS_EXPORT void *clampArrayValues(void);
extern ACOUSTICMATERIALS_EXPORT void *decimalValuesFromCSV(void);
extern ACOUSTICMATERIALS_EXPORT void *integerValuesFromCSV(void);
extern ACOUSTICMATERIALS_EXPORT void *valueIsBetween(void);
#ifndef __cplusplus
/* GUESS: semantic_pair layout and operator== return type unknown; exported via C alias to avoid libc++. */
extern ACOUSTICMATERIALS_EXPORT void *am_stub_semantic_pair_eq(void) __asm__("__ZeqRK13semantic_pairS1_");
#endif

/* GUESS: exact types, sizes, mutability, pointee layouts, and initial values unknown. */
extern ACOUSTICMATERIALS_EXPORT void *SemanticsTableCached;
extern ACOUSTICMATERIALS_EXPORT void *_dbPtr;
extern ACOUSTICMATERIALS_EXPORT void *_defaultMaterial;
extern ACOUSTICMATERIALS_EXPORT void *_parameterFilter;
#ifdef __cplusplus
}
#endif

ACOUSTICMATERIALS_EXPORT
@interface AMAbsorption : NSObject
@end

ACOUSTICMATERIALS_EXPORT
@interface AMDatabase : NSObject
@end

ACOUSTICMATERIALS_EXPORT
@interface AMScattering : NSObject
@end

ACOUSTICMATERIALS_EXPORT
@interface AMSoundReductionIndex : NSObject
@end

ACOUSTICMATERIALS_EXPORT
@interface SemanticsTable : NSObject
@end

#endif
