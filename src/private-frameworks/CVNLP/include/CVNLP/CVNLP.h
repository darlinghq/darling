/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CVNLP_H
#define CVNLP_H

#import <Foundation/Foundation.h>

#ifndef CVNLP_EXPORT
#define CVNLP_EXPORT __attribute__((visibility("default")))
#endif

CVNLP_EXPORT extern NSString * const CVNLPBeamEndToken;
CVNLP_EXPORT extern NSString * const CVNLPBeamScore;
CVNLP_EXPORT extern NSString * const CVNLPBeamSearchBeamID;
CVNLP_EXPORT extern NSString * const CVNLPBeamSearchBlacklistRules;
CVNLP_EXPORT extern NSString * const CVNLPBeamSearchIncludeLanguageModel;
CVNLP_EXPORT extern NSString * const CVNLPBeamSearchLengthNormalizationFactor;
CVNLP_EXPORT extern NSString * const CVNLPBeamSearchNextTokenID;
CVNLP_EXPORT extern NSString * const CVNLPBeamSearchNextTokenMetaData;
CVNLP_EXPORT extern NSString * const CVNLPBeamSearchNextTokenSoftmaxValues;
CVNLP_EXPORT extern NSString * const CVNLPBeamSearchOutputVocabFilterList;
CVNLP_EXPORT extern NSString * const CVNLPBeamSearchOutputVocabMap;
CVNLP_EXPORT extern NSString * const CVNLPBeamSearchOutputVocabPath;
CVNLP_EXPORT extern NSString * const CVNLPBeamSearchOutputVocabSize;
CVNLP_EXPORT extern NSString * const CVNLPBeamSearchSize;
CVNLP_EXPORT extern NSString * const CVNLPBeamTokens;
CVNLP_EXPORT extern NSString * const CVNLPCLIPModelEspressoEngine;
CVNLP_EXPORT extern NSString * const CVNLPCLIPModelName;
CVNLP_EXPORT extern NSString * const CVNLPCLIPModelNameDefaultValue;
CVNLP_EXPORT extern NSString * const CVNLPCLIPModelURL;
CVNLP_EXPORT extern NSString * const CVNLPCaptionEnableGenderedCaptions;
CVNLP_EXPORT extern NSString * const CVNLPCaptionFilterTokens;
CVNLP_EXPORT extern NSString * const CVNLPCaptionLanguage;
CVNLP_EXPORT extern NSString * const CVNLPCaptionModelLSTM;
CVNLP_EXPORT extern NSString * const CVNLPCaptionModelPath;
CVNLP_EXPORT extern NSString * const CVNLPCaptionModelTransformer;
CVNLP_EXPORT extern NSString * const CVNLPCaptionModelType;
CVNLP_EXPORT extern NSString * const CVNLPCaptionScaleMethod;
CVNLP_EXPORT extern NSString * const CVNLPCaptionScaleMethodCGInterpolationHigh;
CVNLP_EXPORT extern NSString * const CVNLPCaptionScaleMethodCGInterpolationLow;
CVNLP_EXPORT extern NSString * const CVNLPCaptionScaleMethodCGInterpolationMedium;
CVNLP_EXPORT extern NSString * const CVNLPCaptionScaleMethodCGInterpolationNone;
CVNLP_EXPORT extern NSString * const CVNLPCaptionScaleMethodvImage;
CVNLP_EXPORT extern NSString * const CVNLPCaptionTrackPerformance;
CVNLP_EXPORT extern NSString * const CVNLPCaptions;
CVNLP_EXPORT extern NSString * const CVNLPCationErrorDomain;
CVNLP_EXPORT extern NSString * const CVNLPErrorDomain;
CVNLP_EXPORT extern NSString * const CVNLPGeneratedCaption;
CVNLP_EXPORT extern NSString * const CVNLPGeneratedCaptionConfidenceLow;
CVNLP_EXPORT extern NSString * const CVNLPGeneratedCaptionScore;
CVNLP_EXPORT extern NSString * const CVNLPImageClassificationIdentifiers;
CVNLP_EXPORT extern NSString * const CVNLPVideoCaptioningModelBeamSearchBeamWidth;
CVNLP_EXPORT extern NSString * const CVNLPVideoCaptioningModelBeamSearchLengthNormalizationAlpha;
CVNLP_EXPORT extern NSString * const CVNLPVideoCaptioningModelBeamSearchMaxSteps;
CVNLP_EXPORT extern NSString * const CVNLPVideoCaptioningModelBeamSearchTopK;
CVNLP_EXPORT extern NSString * const CVNLPVideoCaptioningModelErrorDomain;
CVNLP_EXPORT extern NSString * const CVNLPVideoCaptioningModelEspressoEngine;
CVNLP_EXPORT extern NSString * const CVNLPVideoCaptioningModelURL;
CVNLP_EXPORT extern NSString * const kCVNLPLanguageModelArchitectureKey;
CVNLP_EXPORT extern NSString * const kCVNLPLanguageModelLocaleKey;
CVNLP_EXPORT extern NSString * const kCVNLPLanguageModelSamplingBeamSizeKey;
CVNLP_EXPORT extern NSString * const kCVNLPLanguageModelSamplingMaxLengthKey;
CVNLP_EXPORT extern NSString * const kCVNLPLanguageModelSamplingMethodKey;
CVNLP_EXPORT extern NSString * const kCVNLPLanguageModelSamplingNucleusThresholdKey;
CVNLP_EXPORT extern NSString * const kCVNLPLanguageModelSamplingNumberKey;
CVNLP_EXPORT extern NSString * const kCVNLPLanguageModelSamplingTopKKey;
CVNLP_EXPORT extern NSString * const kCVNLPLanguageModelTokenTypeKey;
CVNLP_EXPORT extern NSString * const kCVNLPLanguageModelURLKey;

/* GUESS: signatures unknown. */
CVNLP_EXPORT void *CVNLPBeamSearchCopyTopBeams(void);
CVNLP_EXPORT void *CVNLPBeamSearchCreate(void);
CVNLP_EXPORT void *CVNLPBeamSearchOneStep(void);
CVNLP_EXPORT void *CVNLPBeamSearchReset(void);
CVNLP_EXPORT void *CVNLPCaptionCopyClassificationResults(void);
CVNLP_EXPORT void *CVNLPCaptionCopyForCVPixelBuffer(void);
CVNLP_EXPORT void *CVNLPCaptionCopyForImage(void);
CVNLP_EXPORT void *CVNLPCaptionCopyForVideo(void);
CVNLP_EXPORT void *CVNLPCaptionCopyPerformanceMetrics(void);
CVNLP_EXPORT void *CVNLPCaptionCreateForCVPixelBuffer(void);
CVNLP_EXPORT void *CVNLPCaptionCreateForImage(void);
CVNLP_EXPORT void *CVNLPCaptionHandlerCreate(void);
CVNLP_EXPORT void *CVNLPCodepointToScriptCode(void);
CVNLP_EXPORT void *CVNLPIsDigitCharLMCodepoint(void);
CVNLP_EXPORT void *CVNLPIsLatinCyrillicMixedScript(void);
CVNLP_EXPORT void *CVNLPIsWhitespaceCharLMCodepoint(void);
CVNLP_EXPORT void *CVNLPIsWordSeparatorForLexicon(void);
CVNLP_EXPORT void *CVNLPLanguageModelConditionalProbability(void);
CVNLP_EXPORT void *CVNLPLanguageModelConditionalProbabilityForTokenID(void);
CVNLP_EXPORT void *CVNLPLanguageModelConditionalProbabilityForTokenString(void);
CVNLP_EXPORT void *CVNLPLanguageModelCopyConditionalProbabilities(void);
CVNLP_EXPORT void *CVNLPLanguageModelCopyConditionalProbabilitiesForTokenIDs(void);
CVNLP_EXPORT void *CVNLPLanguageModelCopyIDTokenMap(void);
CVNLP_EXPORT void *CVNLPLanguageModelCopyNextTokenConditionalProbabilitiesOverVocabulary(void);
CVNLP_EXPORT void *CVNLPLanguageModelCopyNextTokenIDConditionalProbabilitiesOverVocabulary(void);
CVNLP_EXPORT void *CVNLPLanguageModelCopyPredictions(void);
CVNLP_EXPORT void *CVNLPLanguageModelCopyTokenIDMap(void);
CVNLP_EXPORT void *CVNLPLanguageModelCreate(void);
CVNLP_EXPORT void *CVNLPLanguageModelLogConditionalProbability(void);
CVNLP_EXPORT void *CVNLPLanguageModelLogConditionalProbabilityForTokenID(void);
CVNLP_EXPORT void *CVNLPLanguageModelLogConditionalProbabilityForTokenString(void);
CVNLP_EXPORT void *CVNLPLanguageModelLogJointProbability(void);
CVNLP_EXPORT void *CVNLPLanguageModelSetTemperature(void);
CVNLP_EXPORT void *CVNLPLanguageModelWithStateConditionalProbability(void);
CVNLP_EXPORT void *CVNLPLanguageModelWithStateConditionalProbabilityForTokenID(void);
CVNLP_EXPORT void *CVNLPLanguageModelWithStateCopyConditionalProbabilitiesOverVocabulary(void);
CVNLP_EXPORT void *CVNLPLanguageModelWithStateCreate(void);
CVNLP_EXPORT void *CVNLPLanguageModelWithStateCreateCopy(void);
CVNLP_EXPORT void *CVNLPLanguageModelWithStateReset(void);
CVNLP_EXPORT void *CVNLPLanguageModelWithStateUpdateWithContext(void);
CVNLP_EXPORT void *CVNLPLanguageModelWithStateUpdateWithContextIDs(void);
CVNLP_EXPORT void *CVNLPLogGeneralFault(void);
CVNLP_EXPORT void *CVNLPNormalizeCodepointForCharLM(void);
CVNLP_EXPORT void *CVNLPShouldIgnoreScriptForLatinCyrillic(void);
CVNLP_EXPORT void *CVNLPShouldUseLexiconContextLogProb(void);
CVNLP_EXPORT void *CVNLPWordTokenIDsForString(void);
CVNLP_EXPORT void *convertToCVNLPTextDecodingResult(void);

CVNLP_EXPORT @interface CVNLPActivationMatrix : NSObject @end
CVNLP_EXPORT @interface CVNLPCLIPEmbedding : NSObject @end
CVNLP_EXPORT @interface CVNLPCLIPModel : NSObject @end
CVNLP_EXPORT @interface CVNLPDecodingLexicon : NSObject @end
CVNLP_EXPORT @interface CVNLPInformationStream : NSObject @end
CVNLP_EXPORT @interface CVNLPLanguageResourceBundle : NSObject @end
CVNLP_EXPORT @interface CVNLPTextDecoder : NSObject @end
CVNLP_EXPORT @interface CVNLPTextDecodingConfiguration : NSObject @end
CVNLP_EXPORT @interface CVNLPTextDecodingContext : NSObject @end
CVNLP_EXPORT @interface CVNLPTextDecodingPath : NSObject @end
CVNLP_EXPORT @interface CVNLPTextDecodingResult : NSObject @end
CVNLP_EXPORT @interface CVNLPTextDecodingResultCandidate : NSObject @end
CVNLP_EXPORT @interface CVNLPTextDecodingToken : NSObject @end
CVNLP_EXPORT @interface CVNLPTokenIDConverter : NSObject @end
CVNLP_EXPORT @interface CVNLPVideoCaptioningModel : NSObject @end
CVNLP_EXPORT @interface CVNLPCTCTextDecoder : CVNLPTextDecoder @end
CVNLP_EXPORT @interface CVNLPDecodingLanguageModel : CVNLPInformationStream @end
CVNLP_EXPORT @interface CVNLPDecodingLexicons : CVNLPInformationStream @end
CVNLP_EXPORT @interface CVNLPTextDecodingBeamSearchConfiguration : CVNLPTextDecodingConfiguration @end

#endif
