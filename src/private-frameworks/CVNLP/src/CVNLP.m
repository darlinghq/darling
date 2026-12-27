/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CVNLP/CVNLP.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CVNLP.m must be compiled with MRC (-fno-objc-arc)"
#endif

CVNLP_EXPORT NSString * const CVNLPBeamEndToken = @"CVNLPBeamEndToken";
CVNLP_EXPORT NSString * const CVNLPBeamScore = @"CVNLPBeamScore";
CVNLP_EXPORT NSString * const CVNLPBeamSearchBeamID = @"CVNLPBeamSearchBeamID";
CVNLP_EXPORT NSString * const CVNLPBeamSearchBlacklistRules = @"CVNLPBeamSearchBlacklistRules";
CVNLP_EXPORT NSString * const CVNLPBeamSearchIncludeLanguageModel = @"CVNLPBeamSearchIncludeLanguageModel";
CVNLP_EXPORT NSString * const CVNLPBeamSearchLengthNormalizationFactor = @"CVNLPBeamSearchLengthNormalizationFactor";
CVNLP_EXPORT NSString * const CVNLPBeamSearchNextTokenID = @"CVNLPBeamSearchNextTokenID";
CVNLP_EXPORT NSString * const CVNLPBeamSearchNextTokenMetaData = @"CVNLPBeamSearchNextTokenMetaData";
CVNLP_EXPORT NSString * const CVNLPBeamSearchNextTokenSoftmaxValues = @"CVNLPBeamSearchNextTokenSoftmaxValues";
CVNLP_EXPORT NSString * const CVNLPBeamSearchOutputVocabFilterList = @"CVNLPBeamSearchOutputVocabFilterList";
CVNLP_EXPORT NSString * const CVNLPBeamSearchOutputVocabMap = @"CVNLPBeamSearchOutputVocabMap";
CVNLP_EXPORT NSString * const CVNLPBeamSearchOutputVocabPath = @"CVNLPBeamSearchOutputVocabPath";
CVNLP_EXPORT NSString * const CVNLPBeamSearchOutputVocabSize = @"CVNLPBeamSearchOutputVocabSize";
CVNLP_EXPORT NSString * const CVNLPBeamSearchSize = @"CVNLPBeamSearchSize";
CVNLP_EXPORT NSString * const CVNLPBeamTokens = @"CVNLPBeamTokens";
CVNLP_EXPORT NSString * const CVNLPCLIPModelEspressoEngine = @"CVNLPCLIPModelEspressoEngine";
CVNLP_EXPORT NSString * const CVNLPCLIPModelName = @"CVNLPCLIPModelName";
CVNLP_EXPORT NSString * const CVNLPCLIPModelNameDefaultValue = @"v3.1";
CVNLP_EXPORT NSString * const CVNLPCLIPModelURL = @"CVNLPCLIPModelURL";
CVNLP_EXPORT NSString * const CVNLPCaptionEnableGenderedCaptions = @"CVNLPCaptionEnableGenderedCaptions";
CVNLP_EXPORT NSString * const CVNLPCaptionFilterTokens = @"CVNLPCaptionFilterTokens";
CVNLP_EXPORT NSString * const CVNLPCaptionLanguage = @"CVNLPCaptionLanguage";
CVNLP_EXPORT NSString * const CVNLPCaptionModelLSTM = @"CVNLPCaptionModelLSTM";
CVNLP_EXPORT NSString * const CVNLPCaptionModelPath = @"CVNLPCaptionModelPath";
CVNLP_EXPORT NSString * const CVNLPCaptionModelTransformer = @"CVNLPCaptionModelTransformer";
CVNLP_EXPORT NSString * const CVNLPCaptionModelType = @"CVNLPCaptionModelType";
CVNLP_EXPORT NSString * const CVNLPCaptionScaleMethod = @"CVNLPCaptionScaleMethod";
CVNLP_EXPORT NSString * const CVNLPCaptionScaleMethodCGInterpolationHigh = @"CVNLPCaptionScaleMethodCGInterpolationHigh";
CVNLP_EXPORT NSString * const CVNLPCaptionScaleMethodCGInterpolationLow = @"CVNLPCaptionScaleMethodCGInterpolationLow";
CVNLP_EXPORT NSString * const CVNLPCaptionScaleMethodCGInterpolationMedium = @"CVNLPCaptionScaleMethodCGInterpolationMedium";
CVNLP_EXPORT NSString * const CVNLPCaptionScaleMethodCGInterpolationNone = @"CVNLPCaptionScaleMethodCGInterpolationNone";
CVNLP_EXPORT NSString * const CVNLPCaptionScaleMethodvImage = @"CVNLPCaptionScaleMethodvImage";
CVNLP_EXPORT NSString * const CVNLPCaptionTrackPerformance = @"CVNLPCaptionTrackPerformance";
CVNLP_EXPORT NSString * const CVNLPCaptions = @"CVNLPCaptions";
CVNLP_EXPORT NSString * const CVNLPCationErrorDomain = @"CVNLPCaptionError";
CVNLP_EXPORT NSString * const CVNLPErrorDomain = @"com.apple.CVNLP";
CVNLP_EXPORT NSString * const CVNLPGeneratedCaption = @"CVNLPGeneratedCaption";
CVNLP_EXPORT NSString * const CVNLPGeneratedCaptionConfidenceLow = @"CVNLPGeneratedCaptionConfidenceLow";
CVNLP_EXPORT NSString * const CVNLPGeneratedCaptionScore = @"CVNLPGeneratedCaptionScore";
CVNLP_EXPORT NSString * const CVNLPImageClassificationIdentifiers = @"CVNLPImageClassificationIdentifiers";
CVNLP_EXPORT NSString * const CVNLPVideoCaptioningModelBeamSearchBeamWidth = @"CVNLPVideoCaptioningModelBeamSearchBeamWidth";
CVNLP_EXPORT NSString * const CVNLPVideoCaptioningModelBeamSearchLengthNormalizationAlpha = @"CVNLPVideoCaptioningModelBeamSearchLengthPenalty";
CVNLP_EXPORT NSString * const CVNLPVideoCaptioningModelBeamSearchMaxSteps = @"CVNLPVideoCaptioningModelBeamSearchMaxSteps";
CVNLP_EXPORT NSString * const CVNLPVideoCaptioningModelBeamSearchTopK = @"CVNLPVideoCaptioningModelBeamSearchTopK";
CVNLP_EXPORT NSString * const CVNLPVideoCaptioningModelErrorDomain = @"CVNLPVideoCaptioningModelError";
CVNLP_EXPORT NSString * const CVNLPVideoCaptioningModelEspressoEngine = @"CVNLPVideoCaptioningModelEspressoEngine";
CVNLP_EXPORT NSString * const CVNLPVideoCaptioningModelURL = @"CVNLPVideoCaptioningModelName";
CVNLP_EXPORT NSString * const kCVNLPLanguageModelArchitectureKey = @"CVNLPLanguageModelArchitectureKey";
CVNLP_EXPORT NSString * const kCVNLPLanguageModelLocaleKey = @"CVNLPLocaleKey";
CVNLP_EXPORT NSString * const kCVNLPLanguageModelSamplingBeamSizeKey = @"CVNLPSamplingBeamSizeKey";
CVNLP_EXPORT NSString * const kCVNLPLanguageModelSamplingMaxLengthKey = @"CVNLPSamplingMaxLengthKey";
CVNLP_EXPORT NSString * const kCVNLPLanguageModelSamplingMethodKey = @"CVNLPSamplingMethodKey";
CVNLP_EXPORT NSString * const kCVNLPLanguageModelSamplingNucleusThresholdKey = @"CVNLPSamplingNucleusThresholdKey";
CVNLP_EXPORT NSString * const kCVNLPLanguageModelSamplingNumberKey = @"CVNLPSamplingNumberKey";
CVNLP_EXPORT NSString * const kCVNLPLanguageModelSamplingTopKKey = @"CVNLPSamplingTopKKey";
CVNLP_EXPORT NSString * const kCVNLPLanguageModelTokenTypeKey = @"CVNLPTokenTypeKey";
CVNLP_EXPORT NSString * const kCVNLPLanguageModelURLKey = @"CVNLPModelURLKey";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown.
 * They return NULL; a caller that expects a floating-point result gets an undefined value. */
#define CVNLP_STUB_FN(fn) CVNLP_EXPORT void *fn(void) { return NULL; }
CVNLP_STUB_FN(CVNLPBeamSearchCopyTopBeams)
CVNLP_STUB_FN(CVNLPBeamSearchCreate)
CVNLP_STUB_FN(CVNLPBeamSearchOneStep)
CVNLP_STUB_FN(CVNLPBeamSearchReset)
CVNLP_STUB_FN(CVNLPCaptionCopyClassificationResults)
CVNLP_STUB_FN(CVNLPCaptionCopyForCVPixelBuffer)
CVNLP_STUB_FN(CVNLPCaptionCopyForImage)
CVNLP_STUB_FN(CVNLPCaptionCopyForVideo)
CVNLP_STUB_FN(CVNLPCaptionCopyPerformanceMetrics)
CVNLP_STUB_FN(CVNLPCaptionCreateForCVPixelBuffer)
CVNLP_STUB_FN(CVNLPCaptionCreateForImage)
CVNLP_STUB_FN(CVNLPCaptionHandlerCreate)
CVNLP_STUB_FN(CVNLPCodepointToScriptCode)
CVNLP_STUB_FN(CVNLPIsDigitCharLMCodepoint)
CVNLP_STUB_FN(CVNLPIsLatinCyrillicMixedScript)
CVNLP_STUB_FN(CVNLPIsWhitespaceCharLMCodepoint)
CVNLP_STUB_FN(CVNLPIsWordSeparatorForLexicon)
CVNLP_STUB_FN(CVNLPLanguageModelConditionalProbability)
CVNLP_STUB_FN(CVNLPLanguageModelConditionalProbabilityForTokenID)
CVNLP_STUB_FN(CVNLPLanguageModelConditionalProbabilityForTokenString)
CVNLP_STUB_FN(CVNLPLanguageModelCopyConditionalProbabilities)
CVNLP_STUB_FN(CVNLPLanguageModelCopyConditionalProbabilitiesForTokenIDs)
CVNLP_STUB_FN(CVNLPLanguageModelCopyIDTokenMap)
CVNLP_STUB_FN(CVNLPLanguageModelCopyNextTokenConditionalProbabilitiesOverVocabulary)
CVNLP_STUB_FN(CVNLPLanguageModelCopyNextTokenIDConditionalProbabilitiesOverVocabulary)
CVNLP_STUB_FN(CVNLPLanguageModelCopyPredictions)
CVNLP_STUB_FN(CVNLPLanguageModelCopyTokenIDMap)
CVNLP_STUB_FN(CVNLPLanguageModelCreate)
CVNLP_STUB_FN(CVNLPLanguageModelLogConditionalProbability)
CVNLP_STUB_FN(CVNLPLanguageModelLogConditionalProbabilityForTokenID)
CVNLP_STUB_FN(CVNLPLanguageModelLogConditionalProbabilityForTokenString)
CVNLP_STUB_FN(CVNLPLanguageModelLogJointProbability)
CVNLP_STUB_FN(CVNLPLanguageModelSetTemperature)
CVNLP_STUB_FN(CVNLPLanguageModelWithStateConditionalProbability)
CVNLP_STUB_FN(CVNLPLanguageModelWithStateConditionalProbabilityForTokenID)
CVNLP_STUB_FN(CVNLPLanguageModelWithStateCopyConditionalProbabilitiesOverVocabulary)
CVNLP_STUB_FN(CVNLPLanguageModelWithStateCreate)
CVNLP_STUB_FN(CVNLPLanguageModelWithStateCreateCopy)
CVNLP_STUB_FN(CVNLPLanguageModelWithStateReset)
CVNLP_STUB_FN(CVNLPLanguageModelWithStateUpdateWithContext)
CVNLP_STUB_FN(CVNLPLanguageModelWithStateUpdateWithContextIDs)
CVNLP_STUB_FN(CVNLPLogGeneralFault)
CVNLP_STUB_FN(CVNLPNormalizeCodepointForCharLM)
CVNLP_STUB_FN(CVNLPShouldIgnoreScriptForLatinCyrillic)
CVNLP_STUB_FN(CVNLPShouldUseLexiconContextLogProb)
CVNLP_STUB_FN(CVNLPWordTokenIDsForString)
CVNLP_STUB_FN(convertToCVNLPTextDecodingResult)
#undef CVNLP_STUB_FN

static inline void CVNLPForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define CVNLP_FWD_CLASS(Cls) \
	CVNLP_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { CVNLPForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { CVNLPForwardInvocation(self, inv); } \
	@end

CVNLP_FWD_CLASS(CVNLPActivationMatrix)
CVNLP_FWD_CLASS(CVNLPCLIPEmbedding)
CVNLP_FWD_CLASS(CVNLPCLIPModel)
CVNLP_FWD_CLASS(CVNLPDecodingLexicon)
CVNLP_FWD_CLASS(CVNLPInformationStream)
CVNLP_FWD_CLASS(CVNLPLanguageResourceBundle)
CVNLP_FWD_CLASS(CVNLPTextDecoder)
CVNLP_FWD_CLASS(CVNLPTextDecodingConfiguration)
CVNLP_FWD_CLASS(CVNLPTextDecodingContext)
CVNLP_FWD_CLASS(CVNLPTextDecodingPath)
CVNLP_FWD_CLASS(CVNLPTextDecodingResult)
CVNLP_FWD_CLASS(CVNLPTextDecodingResultCandidate)
CVNLP_FWD_CLASS(CVNLPTextDecodingToken)
CVNLP_FWD_CLASS(CVNLPTokenIDConverter)
CVNLP_FWD_CLASS(CVNLPVideoCaptioningModel)
CVNLP_FWD_CLASS(CVNLPCTCTextDecoder)
CVNLP_FWD_CLASS(CVNLPDecodingLanguageModel)
CVNLP_FWD_CLASS(CVNLPDecodingLexicons)
CVNLP_FWD_CLASS(CVNLPTextDecodingBeamSearchConfiguration)

#undef CVNLP_FWD_CLASS
