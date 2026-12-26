/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <Montreal/Montreal.h>
#include <errno.h>
#include <stdio.h>

#define MONTREAL_EXPORT __attribute__((visibility("default")))

/* All 82 unprobed stubs are GUESS by elimination; returning 0 may read as success. */
static void *montreal_stub_impl(const char *name) {
	int saved_errno = errno;
	(void)fprintf(stderr, "STUB: Montreal: %s (unimplemented)\n", name);
	(void)fflush(stderr);
	errno = saved_errno;
	return NULL;
}

#define MONTREAL_STUB(name) \
	MONTREAL_EXPORT void *name(void) { return montreal_stub_impl(#name); }

/* 117 CFStringRef constants verbatim from a Darling guest probe (Rung 4). */
MONTREAL_EXPORT const CFStringRef MLPModelGenerateFormatCompact = CFSTR("MLPModelGenerateFormatCompact");
MONTREAL_EXPORT const CFStringRef MLPModelGenerateFormatJSON = CFSTR("MLPModelGenerateFormatJSON");
MONTREAL_EXPORT const CFStringRef MLPModelGenerateFormatKey = CFSTR("MLPModelGenerateFormatKey");
MONTREAL_EXPORT const CFStringRef MLPModelSampleDataBatchOfSequencesKey = CFSTR("MLPModelSampleDataBatchOfSequencesKey");
MONTREAL_EXPORT const CFStringRef MLPModelSampleDataFeatureValuesKey = CFSTR("MLPModelSampleDataFeatureValuesKey");
MONTREAL_EXPORT const CFStringRef MLPModelSampleDataLabelsKey = CFSTR("MLPModelSampleDataLabelsKey");
MONTREAL_EXPORT const CFStringRef MLPModelSampleDataSequenceLabelsKey = CFSTR("MLPModelSampleDataSequenceLabelsKey");
MONTREAL_EXPORT const CFStringRef MLPModelSampleDataSequenceValuesKey = CFSTR("MLPModelSampleDataSequenceValuesKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerBatchSizeKey = CFSTR("MLPModelTrainerBatchSizeKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerBpcKey = CFSTR("MLPModelTrainerBpcKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerComputeLossOnEvaluationKey = CFSTR("MLPModelTrainerComputeLossOnEvaluationKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerConfusionMatrixKey = CFSTR("MLPModelTrainerConfusionMatrixKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerDataLayoutFeatureChannelsxHeightxWidth = CFSTR("MLPModelTrainerDataLayoutFeatureChannelsxHeightxWidth");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerDataLayoutHeightxWidthxFeatureChannels = CFSTR("MLPModelTrainerDataLayoutHeightxWidthxFeatureChannels");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerDataLayoutKey = CFSTR("MLPModelTrainerDataLayoutKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerEmbeddingDimensionKey = CFSTR("MLPModelTrainerEmbeddingDimensionKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerEvaluationBatchSizeKey = CFSTR("MLPModelTrainerEvaluationBatchSizeKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerGradientClipMaximum = CFSTR("MLPModelTrainerGradientClipMaximum");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerGradientClipMinimum = CFSTR("MLPModelTrainerGradientClipMinimum");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerInputChannelsKey = CFSTR("MLPModelTrainerInputChannelsKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerInputHeightKey = CFSTR("MLPModelTrainerInputHeightKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerInputLengthKey = CFSTR("MLPModelTrainerInputLengthKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerLearningRateDecayRateKey = CFSTR("MLPModelTrainerLearningRateDecayRateKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerLearningRateDecayStairCaseKey = CFSTR("MLPModelTrainerLearningRateDecayStairCaseKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerLearningRateDecayStepsKey = CFSTR("MLPModelTrainerLearningRateDecayStepsKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerLearningRateKey = CFSTR("MLPModelTrainerLearningRateKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerLossBatchSizeKey = CFSTR("MLPModelTrainerLossBatchSizeKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerLossValueKey = CFSTR("MLPModelTrainerLossValueKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerNoImprovementWindowKey = CFSTR("MLPModelTrainerNoImprovementWindowKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerNumberOfEpochsKey = CFSTR("MLPModelTrainerNumberOfEpochsKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerNumberOfLabelsKey = CFSTR("MLPModelTrainerNumberOfLabelsKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerOptimizerAdam = CFSTR("MLPModelTrainerOptimizerAdam");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerOptimizerAlgorithmKey = CFSTR("MLPModelTrainerOptimizerAlgorithmKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerOptimizerMomentumKey = CFSTR("MLPModelTrainerOptimizerMomentumKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerOptimizerSGD = CFSTR("MLPModelTrainerOptimizerSGD");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerOverallAccuracyKey = CFSTR("MLPModelTrainerOverallAccuracyKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerPerClassPrecisionKey = CFSTR("MLPModelTrainerPerClassPrecisionKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerPerClassRecallKey = CFSTR("MLPModelTrainerPerClassRecallKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerPerplexityKey = CFSTR("MLPModelTrainerPerplexityKey");
MONTREAL_EXPORT const CFStringRef MLPModelTrainerVocabSizeKey = CFSTR("MLPModelTrainerVocabSizeKey");
MONTREAL_EXPORT const CFStringRef MRLNeuralNetworkErrorDomain = CFSTR("com.apple.MRLNeuralNetwork");
MONTREAL_EXPORT const CFStringRef MRLNeuralNetworkEvaluateInputDataKey = CFSTR("MRLNeuralNetworkEvaluateInputDataKey");
MONTREAL_EXPORT const CFStringRef MRLNeuralNetworkEvaluateOutputLabelKey = CFSTR("MRLNeuralNetworkEvaluateOutputLabelKey");
MONTREAL_EXPORT const CFStringRef kHTAcquisitionExpectedImprovement = CFSTR("HTAcquisitionExpectedImprovement");
MONTREAL_EXPORT const CFStringRef kHTAcquisitionKey = CFSTR("HTAcquisitionKey");
MONTREAL_EXPORT const CFStringRef kHTAcquisitionProbabilityOfImprovement = CFSTR("HTAcquisitionProbabilityOfImprovement");
MONTREAL_EXPORT const CFStringRef kHTAcquisitionUpperConfidenceBound = CFSTR("HTAcquisitionUpperConfidenceBound");
MONTREAL_EXPORT const CFStringRef kHTAlgorithmGaussianProcess = CFSTR("HTAlgorithmGaussianProcess");
MONTREAL_EXPORT const CFStringRef kHTAlgorithmKey = CFSTR("HTAlgorithmKey");
MONTREAL_EXPORT const CFStringRef kHTAlgorithmRandom = CFSTR("HTAlgorithmRandom");
MONTREAL_EXPORT const CFStringRef kHTCallbackIntervalKey = CFSTR("HTCallbackIntervalKey");
MONTREAL_EXPORT const CFStringRef kHTInitialParameterValuesKey = CFSTR("HTInitialParameterValuesKey");
MONTREAL_EXPORT const CFStringRef kHTKernelARDSquaredExponential = CFSTR("HTKernelARDSquaredExponential");
MONTREAL_EXPORT const CFStringRef kHTKernelKey = CFSTR("HTKernelKey");
MONTREAL_EXPORT const CFStringRef kHTKernelMaternFiveHalves = CFSTR("HTKernelMaternFiveHalves");
MONTREAL_EXPORT const CFStringRef kHTKernelSquaredExponential = CFSTR("HTKernelSquaredExponential");
MONTREAL_EXPORT const CFStringRef kHTOptimizationDirectionKey = CFSTR("HTOptimizationDirectionKey");
MONTREAL_EXPORT const CFStringRef kHTOptimizationDirectionMaximize = CFSTR("HTOptimizationDirectionMaximize");
MONTREAL_EXPORT const CFStringRef kHTOptimizationDirectionMinimize = CFSTR("HTOptimizationDirectionMinimize");
MONTREAL_EXPORT const CFStringRef kHTParameterDimensionKey = CFSTR("HTParameterDimensionKey");
MONTREAL_EXPORT const CFStringRef kHTParameterMaximumValueKey = CFSTR("HTParameterMaximumValueKey");
MONTREAL_EXPORT const CFStringRef kHTParameterMinimumValueKey = CFSTR("HTParameterMinimumValueKey");
MONTREAL_EXPORT const CFStringRef kHTParameterNameKey = CFSTR("HTParameterNameKey");
MONTREAL_EXPORT const CFStringRef kHTParameterTypeContinuous = CFSTR("HTParameterTypeContinuous");
MONTREAL_EXPORT const CFStringRef kHTParameterTypeIntegral = CFSTR("HTParameterTypeIntegral");
MONTREAL_EXPORT const CFStringRef kHTParameterTypeKey = CFSTR("HTParameterTypeKey");
MONTREAL_EXPORT const CFStringRef kHTRandomSeedKey = CFSTR("HTRandomSeedKey");
MONTREAL_EXPORT const CFStringRef kHTStopConditionMaxIterationsKey = CFSTR("HTStopConditionMaxIterationsKey");
MONTREAL_EXPORT const CFStringRef kHTStopConditionMinDeltaKey = CFSTR("HTStopConditionMinDeltaKey");
MONTREAL_EXPORT const CFStringRef kHTStopConditionPatienceKey = CFSTR("HTStopConditionPatienceKey");
MONTREAL_EXPORT const CFStringRef kMRLEmbeddingMemoryModelEmbeddingDimensionKey = CFSTR("MRLEmbeddingMemoryModelEmbeddingDimensionKey");
MONTREAL_EXPORT const CFStringRef kMRLEmbeddingMemoryModelSizeKey = CFSTR("MRLEmbeddingMemoryModelSizeKey");
MONTREAL_EXPORT const CFStringRef kMRLModelBeta1Key = CFSTR("beta1");
MONTREAL_EXPORT const CFStringRef kMRLModelBeta2Key = CFSTR("beta2");
MONTREAL_EXPORT const CFStringRef kMRLModelDataKey = CFSTR("modelData");
MONTREAL_EXPORT const CFStringRef kMRLModelEmbeddingLocationKey = CFSTR("embeddingFileLocation");
MONTREAL_EXPORT const CFStringRef kMRLModelErrorCountKey = CFSTR("errorCount");
MONTREAL_EXPORT const CFStringRef kMRLModelErrorRateKey = CFSTR("errorRate");
MONTREAL_EXPORT const CFStringRef kMRLModelEstimatorTypeKey = CFSTR("estimatorType");
MONTREAL_EXPORT const CFStringRef kMRLModelFileLocationKey = CFSTR("fileLocation");
MONTREAL_EXPORT const CFStringRef kMRLModelHiddenNodesKey = CFSTR("nHiddenNodes");
MONTREAL_EXPORT const CFStringRef kMRLModelInputEncodingKey = CFSTR("inputEncoding");
MONTREAL_EXPORT const CFStringRef kMRLModelLearningRateKey = CFSTR("learningRate");
MONTREAL_EXPORT const CFStringRef kMRLModelLogProbabilityKey = CFSTR("logProbability");
MONTREAL_EXPORT const CFStringRef kMRLModelModelConfigKey = CFSTR("modelConfig");
MONTREAL_EXPORT const CFStringRef kMRLModelNumThreadsKey = CFSTR("numThreads");
MONTREAL_EXPORT const CFStringRef kMRLModelParameterSizeKey = CFSTR("layerParametersSize");
MONTREAL_EXPORT const CFStringRef kMRLModelParametersKey = CFSTR("layerParameters");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkModelTypeE5RT = CFSTR("EspressoE5RT");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkModelTypeEspressoModel = CFSTR("Espresso");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkModelTypeFlatModel = CFSTR("FlatModel");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkModelTypeNLModel = CFSTR("NLModel");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkOptionANEEndNodeName = CFSTR("MRLNeuralNetworkOptionANEEndNodeName");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkOptionANENetworkURLKey = CFSTR("MRLNeuralNetworkOptionANENetworkURLKey");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkOptionANEStartNodeName = CFSTR("MRLNeuralNetworkOptionANEStartNodeName");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkOptionEngineKey = CFSTR("MRLNeuralNetworkOptionEngineKey");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkOptionInputNamesKey = CFSTR("MRLNeuralNetworkOptionInputNamesKey");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkOptionModelDataKey = CFSTR("MRLNeuralNetworkOptionModelDataKey");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkOptionModelNameKey = CFSTR("MRLNeuralNetworkOptionModelNameKey");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkOptionModelTypeKey = CFSTR("kMRLNeuralNetworkOptionModelTypeKey");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkOptionModelURLKey = CFSTR("MRLNeuralNetworkOptionModelURLKey");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkOptionModelVersionKey = CFSTR("MRLNeuralNetworkOptionModelVersionKey");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkOptionOutputNamesKey = CFSTR("MRLNeuralNetworkOptionOutputNamesKey");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkOptionQuantizationParamsKey = CFSTR("MRLNeuralNetworkOptionQuantizationParamsKey");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkOptionQuantizationSchemeLinearInt8RangeMaxKey = CFSTR("MRLNeuralNetworkOptionQuantizationSchemeLinearInt8RangeMaxKey");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkOptionQuantizationSchemeLinearInt8RangeMinKey = CFSTR("MRLNeuralNetworkOptionQuantizationSchemeLinearInt8RangeMinKey");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkOptionQuantizationSchemeNameKey = CFSTR("MRLNeuralNetworkOptionQuantizationSchemeNameKey");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkOptionQuantizationSchemeNameLinearInt8 = CFSTR("MRLNeuralNetworkOptionQuantizationSchemeNameLinearInt8");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkTensorInfoChannelKey = CFSTR("Channel");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkTensorInfoDataTypeKey = CFSTR("DataType");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkTensorInfoHeightKey = CFSTR("Height");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkTensorInfoInputDimensionKey = CFSTR("InputDimension");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkTensorInfoSequenceLengthKey = CFSTR("SequenceLength");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkTensorInfoShapeDimensionKey = CFSTR("ShapeDimension");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkTensorInfoWidthKey = CFSTR("Width");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkTensorInfoisBatchFirstKey = CFSTR("isBatchFirst");
MONTREAL_EXPORT const CFStringRef kMRLNeuralNetworkTensorInfoisChannelLastKey = CFSTR("isChannelLast");

/* 82 unprobed C function stubs (GUESS by elimination, not probed). */
MONTREAL_STUB(HTTuneParameters)
MONTREAL_STUB(MLPModelTrainerComputeInference)
MONTREAL_STUB(MLPModelTrainerCreate)
MONTREAL_STUB(MLPModelTrainerCreateWithModel)
MONTREAL_STUB(MLPModelTrainerEvaluateModel)
MONTREAL_STUB(MLPModelTrainerTrain)
MONTREAL_STUB(MLPModelTrainerTrainModel)
MONTREAL_STUB(MRLEmbeddingMemoryModelAddEmbedding)
MONTREAL_STUB(MRLEmbeddingMemoryModelCreate)
MONTREAL_STUB(MRLEmbeddingMemoryModelGetOutputDistances)
MONTREAL_STUB(MRLInitLayerParameters)
MONTREAL_STUB(MRLModelCompile)
MONTREAL_STUB(MRLModelConvertFlatWeights)
MONTREAL_STUB(MRLModelCopyFlatWeights)
MONTREAL_STUB(MRLModelCopyQuantizedSerializedData)
MONTREAL_STUB(MRLModelCopySerializedData)
MONTREAL_STUB(MRLModelCreate)
MONTREAL_STUB(MRLModelEvaluate)
MONTREAL_STUB(MRLModelGetIOMappings)
MONTREAL_STUB(MRLModelGetInputSize)
MONTREAL_STUB(MRLModelGetOutputSize)
MONTREAL_STUB(MRLModelGetWeights)
MONTREAL_STUB(MRLModelInitEpoch)
MONTREAL_STUB(MRLModelLock)
MONTREAL_STUB(MRLModelRecognize)
MONTREAL_STUB(MRLModelRecognizeIncremental)
MONTREAL_STUB(MRLModelRecognizeIncrementalClassPlusSuffixIds)
MONTREAL_STUB(MRLModelRecognizeIncrementalOneClassOnly)
MONTREAL_STUB(MRLModelRecognizeIncrementalTopN)
MONTREAL_STUB(MRLModelRecognizeTopN)
MONTREAL_STUB(MRLModelRecognizeVectors)
MONTREAL_STUB(MRLModelRecognizeVectorsIncremental)
MONTREAL_STUB(MRLModelRecognizeVectorsIncrementalTopN)
MONTREAL_STUB(MRLModelRecognizeVectorsTopN)
MONTREAL_STUB(MRLModelRelease)
MONTREAL_STUB(MRLModelReset)
MONTREAL_STUB(MRLModelSetMaxSequenceLength)
MONTREAL_STUB(MRLModelStateCreate)
MONTREAL_STUB(MRLModelStateCreateDescription)
MONTREAL_STUB(MRLModelStateIsEmpty)
MONTREAL_STUB(MRLModelStatePieceData)
MONTREAL_STUB(MRLModelStatePieceSize)
MONTREAL_STUB(MRLModelStateRelease)
MONTREAL_STUB(MRLModelStateReset)
MONTREAL_STUB(MRLModelStateRestore)
MONTREAL_STUB(MRLModelStateSave)
MONTREAL_STUB(MRLModelStateSize)
MONTREAL_STUB(MRLModelTrainBatch)
MONTREAL_STUB(MRLModelUnlock)
MONTREAL_STUB(MRLNeuralNetworkAddNode)
MONTREAL_STUB(MRLNeuralNetworkAppendIncrementalState)
MONTREAL_STUB(MRLNeuralNetworkClear)
MONTREAL_STUB(MRLNeuralNetworkConnectNodes)
MONTREAL_STUB(MRLNeuralNetworkCopyEvaluationResults)
MONTREAL_STUB(MRLNeuralNetworkCopyIncrementalStates)
MONTREAL_STUB(MRLNeuralNetworkCopyInputNamesAndDimensions)
MONTREAL_STUB(MRLNeuralNetworkCopyModelData)
MONTREAL_STUB(MRLNeuralNetworkCopyOutputNamesAndDimensions)
MONTREAL_STUB(MRLNeuralNetworkCopyOutputTensor)
MONTREAL_STUB(MRLNeuralNetworkCopyStates)
MONTREAL_STUB(MRLNeuralNetworkCreate)
MONTREAL_STUB(MRLNeuralNetworkCreateModelContainerWithJSON)
MONTREAL_STUB(MRLNeuralNetworkDeclareOutput)
MONTREAL_STUB(MRLNeuralNetworkGetNodeParams)
MONTREAL_STUB(MRLNeuralNetworkGetOutput)
MONTREAL_STUB(MRLNeuralNetworkGetOutputDimension)
MONTREAL_STUB(MRLNeuralNetworkIncrementalStateCreate)
MONTREAL_STUB(MRLNeuralNetworkModelLock)
MONTREAL_STUB(MRLNeuralNetworkModelUnLock)
MONTREAL_STUB(MRLNeuralNetworkPredict)
MONTREAL_STUB(MRLNeuralNetworkResetIncrementalState)
MONTREAL_STUB(MRLNeuralNetworkSave)
MONTREAL_STUB(MRLNeuralNetworkSetInput)
MONTREAL_STUB(MRLNeuralNetworkSetInputTensor)
MONTREAL_STUB(MRLNeuralNetworkSetPartialOutputIndices)
MONTREAL_STUB(MRLNeuralNetworkSetPartialOutputRange)
MONTREAL_STUB(MRLNeuralNetworkStateCreate)
MONTREAL_STUB(MRLNeuralNetworkStateSetData)
MONTREAL_STUB(MRLNeuralNetworkTensorAppendData)
MONTREAL_STUB(MRLNeuralNetworkTensorCopyShape)
MONTREAL_STUB(MRLNeuralNetworkTensorCreate)
MONTREAL_STUB(MRLNeuralNetworkTensorGetData)

#undef MONTREAL_STUB
#undef MONTREAL_EXPORT
