// CFLAGS: -framework CoreFoundation
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <errno.h>
#include <mach-o/loader.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char *const kDefaultPath =
	"/System/Library/PrivateFrameworks/Montreal.framework/Versions/A/Montreal";
static const char *const kIdSuffix = "/Montreal.framework/Versions/A/Montreal";
static const uint32_t kCompatVer = (1u << 16);
static const uint32_t kCurrentVer = (178u << 16);

struct cfstring_expect {
	const char *sym;
	CFStringRef value;
};

static const struct cfstring_expect kStrings[] = {
	{ "MLPModelGenerateFormatCompact", CFSTR("MLPModelGenerateFormatCompact") },
	{ "MLPModelGenerateFormatJSON", CFSTR("MLPModelGenerateFormatJSON") },
	{ "MLPModelGenerateFormatKey", CFSTR("MLPModelGenerateFormatKey") },
	{ "MLPModelSampleDataBatchOfSequencesKey", CFSTR("MLPModelSampleDataBatchOfSequencesKey") },
	{ "MLPModelSampleDataFeatureValuesKey", CFSTR("MLPModelSampleDataFeatureValuesKey") },
	{ "MLPModelSampleDataLabelsKey", CFSTR("MLPModelSampleDataLabelsKey") },
	{ "MLPModelSampleDataSequenceLabelsKey", CFSTR("MLPModelSampleDataSequenceLabelsKey") },
	{ "MLPModelSampleDataSequenceValuesKey", CFSTR("MLPModelSampleDataSequenceValuesKey") },
	{ "MLPModelTrainerBatchSizeKey", CFSTR("MLPModelTrainerBatchSizeKey") },
	{ "MLPModelTrainerBpcKey", CFSTR("MLPModelTrainerBpcKey") },
	{ "MLPModelTrainerComputeLossOnEvaluationKey", CFSTR("MLPModelTrainerComputeLossOnEvaluationKey") },
	{ "MLPModelTrainerConfusionMatrixKey", CFSTR("MLPModelTrainerConfusionMatrixKey") },
	{ "MLPModelTrainerDataLayoutFeatureChannelsxHeightxWidth", CFSTR("MLPModelTrainerDataLayoutFeatureChannelsxHeightxWidth") },
	{ "MLPModelTrainerDataLayoutHeightxWidthxFeatureChannels", CFSTR("MLPModelTrainerDataLayoutHeightxWidthxFeatureChannels") },
	{ "MLPModelTrainerDataLayoutKey", CFSTR("MLPModelTrainerDataLayoutKey") },
	{ "MLPModelTrainerEmbeddingDimensionKey", CFSTR("MLPModelTrainerEmbeddingDimensionKey") },
	{ "MLPModelTrainerEvaluationBatchSizeKey", CFSTR("MLPModelTrainerEvaluationBatchSizeKey") },
	{ "MLPModelTrainerGradientClipMaximum", CFSTR("MLPModelTrainerGradientClipMaximum") },
	{ "MLPModelTrainerGradientClipMinimum", CFSTR("MLPModelTrainerGradientClipMinimum") },
	{ "MLPModelTrainerInputChannelsKey", CFSTR("MLPModelTrainerInputChannelsKey") },
	{ "MLPModelTrainerInputHeightKey", CFSTR("MLPModelTrainerInputHeightKey") },
	{ "MLPModelTrainerInputLengthKey", CFSTR("MLPModelTrainerInputLengthKey") },
	{ "MLPModelTrainerLearningRateDecayRateKey", CFSTR("MLPModelTrainerLearningRateDecayRateKey") },
	{ "MLPModelTrainerLearningRateDecayStairCaseKey", CFSTR("MLPModelTrainerLearningRateDecayStairCaseKey") },
	{ "MLPModelTrainerLearningRateDecayStepsKey", CFSTR("MLPModelTrainerLearningRateDecayStepsKey") },
	{ "MLPModelTrainerLearningRateKey", CFSTR("MLPModelTrainerLearningRateKey") },
	{ "MLPModelTrainerLossBatchSizeKey", CFSTR("MLPModelTrainerLossBatchSizeKey") },
	{ "MLPModelTrainerLossValueKey", CFSTR("MLPModelTrainerLossValueKey") },
	{ "MLPModelTrainerNoImprovementWindowKey", CFSTR("MLPModelTrainerNoImprovementWindowKey") },
	{ "MLPModelTrainerNumberOfEpochsKey", CFSTR("MLPModelTrainerNumberOfEpochsKey") },
	{ "MLPModelTrainerNumberOfLabelsKey", CFSTR("MLPModelTrainerNumberOfLabelsKey") },
	{ "MLPModelTrainerOptimizerAdam", CFSTR("MLPModelTrainerOptimizerAdam") },
	{ "MLPModelTrainerOptimizerAlgorithmKey", CFSTR("MLPModelTrainerOptimizerAlgorithmKey") },
	{ "MLPModelTrainerOptimizerMomentumKey", CFSTR("MLPModelTrainerOptimizerMomentumKey") },
	{ "MLPModelTrainerOptimizerSGD", CFSTR("MLPModelTrainerOptimizerSGD") },
	{ "MLPModelTrainerOverallAccuracyKey", CFSTR("MLPModelTrainerOverallAccuracyKey") },
	{ "MLPModelTrainerPerClassPrecisionKey", CFSTR("MLPModelTrainerPerClassPrecisionKey") },
	{ "MLPModelTrainerPerClassRecallKey", CFSTR("MLPModelTrainerPerClassRecallKey") },
	{ "MLPModelTrainerPerplexityKey", CFSTR("MLPModelTrainerPerplexityKey") },
	{ "MLPModelTrainerVocabSizeKey", CFSTR("MLPModelTrainerVocabSizeKey") },
	{ "MRLNeuralNetworkErrorDomain", CFSTR("com.apple.MRLNeuralNetwork") },
	{ "MRLNeuralNetworkEvaluateInputDataKey", CFSTR("MRLNeuralNetworkEvaluateInputDataKey") },
	{ "MRLNeuralNetworkEvaluateOutputLabelKey", CFSTR("MRLNeuralNetworkEvaluateOutputLabelKey") },
	{ "kHTAcquisitionExpectedImprovement", CFSTR("HTAcquisitionExpectedImprovement") },
	{ "kHTAcquisitionKey", CFSTR("HTAcquisitionKey") },
	{ "kHTAcquisitionProbabilityOfImprovement", CFSTR("HTAcquisitionProbabilityOfImprovement") },
	{ "kHTAcquisitionUpperConfidenceBound", CFSTR("HTAcquisitionUpperConfidenceBound") },
	{ "kHTAlgorithmGaussianProcess", CFSTR("HTAlgorithmGaussianProcess") },
	{ "kHTAlgorithmKey", CFSTR("HTAlgorithmKey") },
	{ "kHTAlgorithmRandom", CFSTR("HTAlgorithmRandom") },
	{ "kHTCallbackIntervalKey", CFSTR("HTCallbackIntervalKey") },
	{ "kHTInitialParameterValuesKey", CFSTR("HTInitialParameterValuesKey") },
	{ "kHTKernelARDSquaredExponential", CFSTR("HTKernelARDSquaredExponential") },
	{ "kHTKernelKey", CFSTR("HTKernelKey") },
	{ "kHTKernelMaternFiveHalves", CFSTR("HTKernelMaternFiveHalves") },
	{ "kHTKernelSquaredExponential", CFSTR("HTKernelSquaredExponential") },
	{ "kHTOptimizationDirectionKey", CFSTR("HTOptimizationDirectionKey") },
	{ "kHTOptimizationDirectionMaximize", CFSTR("HTOptimizationDirectionMaximize") },
	{ "kHTOptimizationDirectionMinimize", CFSTR("HTOptimizationDirectionMinimize") },
	{ "kHTParameterDimensionKey", CFSTR("HTParameterDimensionKey") },
	{ "kHTParameterMaximumValueKey", CFSTR("HTParameterMaximumValueKey") },
	{ "kHTParameterMinimumValueKey", CFSTR("HTParameterMinimumValueKey") },
	{ "kHTParameterNameKey", CFSTR("HTParameterNameKey") },
	{ "kHTParameterTypeContinuous", CFSTR("HTParameterTypeContinuous") },
	{ "kHTParameterTypeIntegral", CFSTR("HTParameterTypeIntegral") },
	{ "kHTParameterTypeKey", CFSTR("HTParameterTypeKey") },
	{ "kHTRandomSeedKey", CFSTR("HTRandomSeedKey") },
	{ "kHTStopConditionMaxIterationsKey", CFSTR("HTStopConditionMaxIterationsKey") },
	{ "kHTStopConditionMinDeltaKey", CFSTR("HTStopConditionMinDeltaKey") },
	{ "kHTStopConditionPatienceKey", CFSTR("HTStopConditionPatienceKey") },
	{ "kMRLEmbeddingMemoryModelEmbeddingDimensionKey", CFSTR("MRLEmbeddingMemoryModelEmbeddingDimensionKey") },
	{ "kMRLEmbeddingMemoryModelSizeKey", CFSTR("MRLEmbeddingMemoryModelSizeKey") },
	{ "kMRLModelBeta1Key", CFSTR("beta1") },
	{ "kMRLModelBeta2Key", CFSTR("beta2") },
	{ "kMRLModelDataKey", CFSTR("modelData") },
	{ "kMRLModelEmbeddingLocationKey", CFSTR("embeddingFileLocation") },
	{ "kMRLModelErrorCountKey", CFSTR("errorCount") },
	{ "kMRLModelErrorRateKey", CFSTR("errorRate") },
	{ "kMRLModelEstimatorTypeKey", CFSTR("estimatorType") },
	{ "kMRLModelFileLocationKey", CFSTR("fileLocation") },
	{ "kMRLModelHiddenNodesKey", CFSTR("nHiddenNodes") },
	{ "kMRLModelInputEncodingKey", CFSTR("inputEncoding") },
	{ "kMRLModelLearningRateKey", CFSTR("learningRate") },
	{ "kMRLModelLogProbabilityKey", CFSTR("logProbability") },
	{ "kMRLModelModelConfigKey", CFSTR("modelConfig") },
	{ "kMRLModelNumThreadsKey", CFSTR("numThreads") },
	{ "kMRLModelParameterSizeKey", CFSTR("layerParametersSize") },
	{ "kMRLModelParametersKey", CFSTR("layerParameters") },
	{ "kMRLNeuralNetworkModelTypeE5RT", CFSTR("EspressoE5RT") },
	{ "kMRLNeuralNetworkModelTypeEspressoModel", CFSTR("Espresso") },
	{ "kMRLNeuralNetworkModelTypeFlatModel", CFSTR("FlatModel") },
	{ "kMRLNeuralNetworkModelTypeNLModel", CFSTR("NLModel") },
	{ "kMRLNeuralNetworkOptionANEEndNodeName", CFSTR("MRLNeuralNetworkOptionANEEndNodeName") },
	{ "kMRLNeuralNetworkOptionANENetworkURLKey", CFSTR("MRLNeuralNetworkOptionANENetworkURLKey") },
	{ "kMRLNeuralNetworkOptionANEStartNodeName", CFSTR("MRLNeuralNetworkOptionANEStartNodeName") },
	{ "kMRLNeuralNetworkOptionEngineKey", CFSTR("MRLNeuralNetworkOptionEngineKey") },
	{ "kMRLNeuralNetworkOptionInputNamesKey", CFSTR("MRLNeuralNetworkOptionInputNamesKey") },
	{ "kMRLNeuralNetworkOptionModelDataKey", CFSTR("MRLNeuralNetworkOptionModelDataKey") },
	{ "kMRLNeuralNetworkOptionModelNameKey", CFSTR("MRLNeuralNetworkOptionModelNameKey") },
	{ "kMRLNeuralNetworkOptionModelTypeKey", CFSTR("kMRLNeuralNetworkOptionModelTypeKey") },
	{ "kMRLNeuralNetworkOptionModelURLKey", CFSTR("MRLNeuralNetworkOptionModelURLKey") },
	{ "kMRLNeuralNetworkOptionModelVersionKey", CFSTR("MRLNeuralNetworkOptionModelVersionKey") },
	{ "kMRLNeuralNetworkOptionOutputNamesKey", CFSTR("MRLNeuralNetworkOptionOutputNamesKey") },
	{ "kMRLNeuralNetworkOptionQuantizationParamsKey", CFSTR("MRLNeuralNetworkOptionQuantizationParamsKey") },
	{ "kMRLNeuralNetworkOptionQuantizationSchemeLinearInt8RangeMaxKey", CFSTR("MRLNeuralNetworkOptionQuantizationSchemeLinearInt8RangeMaxKey") },
	{ "kMRLNeuralNetworkOptionQuantizationSchemeLinearInt8RangeMinKey", CFSTR("MRLNeuralNetworkOptionQuantizationSchemeLinearInt8RangeMinKey") },
	{ "kMRLNeuralNetworkOptionQuantizationSchemeNameKey", CFSTR("MRLNeuralNetworkOptionQuantizationSchemeNameKey") },
	{ "kMRLNeuralNetworkOptionQuantizationSchemeNameLinearInt8", CFSTR("MRLNeuralNetworkOptionQuantizationSchemeNameLinearInt8") },
	{ "kMRLNeuralNetworkTensorInfoChannelKey", CFSTR("Channel") },
	{ "kMRLNeuralNetworkTensorInfoDataTypeKey", CFSTR("DataType") },
	{ "kMRLNeuralNetworkTensorInfoHeightKey", CFSTR("Height") },
	{ "kMRLNeuralNetworkTensorInfoInputDimensionKey", CFSTR("InputDimension") },
	{ "kMRLNeuralNetworkTensorInfoSequenceLengthKey", CFSTR("SequenceLength") },
	{ "kMRLNeuralNetworkTensorInfoShapeDimensionKey", CFSTR("ShapeDimension") },
	{ "kMRLNeuralNetworkTensorInfoWidthKey", CFSTR("Width") },
	{ "kMRLNeuralNetworkTensorInfoisBatchFirstKey", CFSTR("isBatchFirst") },
	{ "kMRLNeuralNetworkTensorInfoisChannelLastKey", CFSTR("isChannelLast") },
};

static const char *const kStubs[] = {
	"HTTuneParameters", "MLPModelTrainerComputeInference", "MLPModelTrainerCreate", "MLPModelTrainerCreateWithModel",
	"MLPModelTrainerEvaluateModel", "MLPModelTrainerTrain", "MLPModelTrainerTrainModel", "MRLEmbeddingMemoryModelAddEmbedding",
	"MRLEmbeddingMemoryModelCreate", "MRLEmbeddingMemoryModelGetOutputDistances", "MRLInitLayerParameters", "MRLModelCompile",
	"MRLModelConvertFlatWeights", "MRLModelCopyFlatWeights", "MRLModelCopyQuantizedSerializedData", "MRLModelCopySerializedData",
	"MRLModelCreate", "MRLModelEvaluate", "MRLModelGetIOMappings", "MRLModelGetInputSize",
	"MRLModelGetOutputSize", "MRLModelGetWeights", "MRLModelInitEpoch", "MRLModelLock",
	"MRLModelRecognize", "MRLModelRecognizeIncremental", "MRLModelRecognizeIncrementalClassPlusSuffixIds", "MRLModelRecognizeIncrementalOneClassOnly",
	"MRLModelRecognizeIncrementalTopN", "MRLModelRecognizeTopN", "MRLModelRecognizeVectors", "MRLModelRecognizeVectorsIncremental",
	"MRLModelRecognizeVectorsIncrementalTopN", "MRLModelRecognizeVectorsTopN", "MRLModelRelease", "MRLModelReset",
	"MRLModelSetMaxSequenceLength", "MRLModelStateCreate", "MRLModelStateCreateDescription", "MRLModelStateIsEmpty",
	"MRLModelStatePieceData", "MRLModelStatePieceSize", "MRLModelStateRelease", "MRLModelStateReset",
	"MRLModelStateRestore", "MRLModelStateSave", "MRLModelStateSize", "MRLModelTrainBatch",
	"MRLModelUnlock", "MRLNeuralNetworkAddNode", "MRLNeuralNetworkAppendIncrementalState", "MRLNeuralNetworkClear",
	"MRLNeuralNetworkConnectNodes", "MRLNeuralNetworkCopyEvaluationResults", "MRLNeuralNetworkCopyIncrementalStates", "MRLNeuralNetworkCopyInputNamesAndDimensions",
	"MRLNeuralNetworkCopyModelData", "MRLNeuralNetworkCopyOutputNamesAndDimensions", "MRLNeuralNetworkCopyOutputTensor", "MRLNeuralNetworkCopyStates",
	"MRLNeuralNetworkCreate", "MRLNeuralNetworkCreateModelContainerWithJSON", "MRLNeuralNetworkDeclareOutput", "MRLNeuralNetworkGetNodeParams",
	"MRLNeuralNetworkGetOutput", "MRLNeuralNetworkGetOutputDimension", "MRLNeuralNetworkIncrementalStateCreate", "MRLNeuralNetworkModelLock",
	"MRLNeuralNetworkModelUnLock", "MRLNeuralNetworkPredict", "MRLNeuralNetworkResetIncrementalState", "MRLNeuralNetworkSave",
	"MRLNeuralNetworkSetInput", "MRLNeuralNetworkSetInputTensor", "MRLNeuralNetworkSetPartialOutputIndices", "MRLNeuralNetworkSetPartialOutputRange",
	"MRLNeuralNetworkStateCreate", "MRLNeuralNetworkStateSetData", "MRLNeuralNetworkTensorAppendData", "MRLNeuralNetworkTensorCopyShape",
	"MRLNeuralNetworkTensorCreate", "MRLNeuralNetworkTensorGetData",
};

_Static_assert(sizeof(kStrings) / sizeof(kStrings[0]) == 117, "expected 117 CFStrings");
_Static_assert(sizeof(kStubs) / sizeof(kStubs[0]) == 82, "expected 82 C stubs");
_Static_assert(sizeof(kStrings) / sizeof(kStrings[0]) + sizeof(kStubs) / sizeof(kStubs[0]) == 199,
	"expected 199 exports");

static int ends_with(const char *s, const char *suffix) {
	size_t slen = strlen(s), sufflen = strlen(suffix);
	return slen >= sufflen && strcmp(s + (slen - sufflen), suffix) == 0;
}

static int dup2_eintr(int oldfd, int newfd) {
	int rc;
	do { rc = dup2(oldfd, newfd); } while (rc == -1 && errno == EINTR);
	return rc;
}

static void restore_stderr_or_die(int saved_fd) {
	if (dup2_eintr(saved_fd, STDERR_FILENO) == -1) {
		(void)fprintf(stdout, "FAIL: fatal: restore STDERR_FILENO failed\n");
		(void)fflush(stdout);
		_exit(2);
	}
	(void)close(saved_fd);
	clearerr(stderr);
}

static const char *checked_dylib_name(const struct load_command *lc) {
	if (lc->cmdsize < sizeof(struct dylib_command)) return NULL;
	const struct dylib_command *dc = (const struct dylib_command *)lc;
	uint32_t name_off = dc->dylib.name.offset;
	if (name_off < sizeof(struct dylib_command) || name_off >= lc->cmdsize) return NULL;
	const char *name = (const char *)lc + name_off;
	return memchr(name, '\0', lc->cmdsize - name_off) != NULL ? name : NULL;
}

static int check_macho(const void *base) {
	if (base == NULL) { fprintf(stderr, "FAIL: dli_fbase is NULL\n"); return 1; }
	const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
	if (mh->magic != MH_MAGIC_64) {
		fprintf(stderr, "FAIL: unexpected Mach-O magic 0x%x\n", mh->magic);
		return 1;
	}
	const uint8_t *cmds = (const uint8_t *)mh + sizeof(struct mach_header_64);
	uint32_t off = 0, load_dylib = 0, weak = 0, reexp = 0, upward = 0, lazy = 0;
	uint32_t dysym = 0, id_dylib = 0, codesig = 0;
	int saw_libsystem = 0, saw_cf = 0, failures = 0;
	for (uint32_t i = 0; i < mh->ncmds; i++) {
		if (off > mh->sizeofcmds || sizeof(struct load_command) > mh->sizeofcmds - off) {
			fprintf(stderr, "FAIL: load command %u header OOB\n", i);
			return failures + 1;
		}
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off ||
			(lc->cmdsize & 7u) != 0) {
			fprintf(stderr, "FAIL: load command %u cmdsize OOB or unaligned\n", i);
			return failures + 1;
		}
		switch (lc->cmd) {
		case LC_LOAD_DYLIB: {
			load_dylib++;
			const char *name = checked_dylib_name(lc);
			if (name == NULL) { fprintf(stderr, "FAIL: invalid LC_LOAD_DYLIB\n"); failures++; break; }
			if (ends_with(name, "/libSystem.B.dylib")) saw_libsystem = 1;
			else if (strstr(name, "/CoreFoundation.framework/") != NULL) saw_cf = 1;
			else { fprintf(stderr, "FAIL: unexpected LC_LOAD_DYLIB: %s\n", name); failures++; }
			break;
		}
		case LC_LOAD_WEAK_DYLIB: weak++; break;
		case LC_REEXPORT_DYLIB: reexp++; break;
		case LC_LOAD_UPWARD_DYLIB: upward++; break;
		case LC_LAZY_LOAD_DYLIB: lazy++; break;
		case LC_DYSYMTAB:
			dysym++;
			if (lc->cmdsize < sizeof(struct dysymtab_command)) {
				fprintf(stderr, "FAIL: truncated LC_DYSYMTAB\n"); failures++; break;
			}
			if (((const struct dysymtab_command *)lc)->nextdefsym != 199u) {
				fprintf(stderr, "FAIL: nextdefsym != 199\n"); failures++;
			}
			break;
		case LC_ID_DYLIB: {
			id_dylib++;
			const char *name = checked_dylib_name(lc);
			if (name == NULL) { fprintf(stderr, "FAIL: invalid LC_ID_DYLIB\n"); failures++; break; }
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dc->dylib.compatibility_version != kCompatVer ||
				dc->dylib.current_version != kCurrentVer || !ends_with(name, kIdSuffix)) {
				fprintf(stderr, "FAIL: bad LC_ID_DYLIB %s (0x%x/0x%x)\n", name,
					dc->dylib.compatibility_version, dc->dylib.current_version);
				failures++;
			}
			break;
		}
		case LC_CODE_SIGNATURE: codesig++; break;
		default: break;
		}
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds) { fprintf(stderr, "FAIL: sizeofcmds mismatch\n"); failures++; }
	if (load_dylib != 2 || !saw_libsystem || !saw_cf) {
		fprintf(stderr, "FAIL: LC_LOAD_DYLIB count=%u libSystem=%d CF=%d\n", load_dylib, saw_libsystem, saw_cf);
		failures++;
	}
	if (weak || reexp || upward || lazy) {
		fprintf(stderr, "FAIL: aux dylib cmds %u/%u/%u/%u\n", weak, reexp, upward, lazy);
		failures++;
	}
	if (dysym != 1 || id_dylib != 1 || codesig < 1) {
		fprintf(stderr, "FAIL: dysym=%u id_dylib=%u codesig=%u\n", dysym, id_dylib, codesig);
		failures++;
	}
	return failures;
}

static int check_stub_capture(void *(*fn)(void), const char *name) {
	int pfd[2];
	if (pipe(pfd) != 0) { fprintf(stderr, "FAIL: pipe %s\n", name); return 1; }
	(void)fflush(stderr);
	int saved = dup(STDERR_FILENO);
	if (saved < 0) {
		fprintf(stderr, "FAIL: dup %s\n", name);
		(void)close(pfd[0]);
		(void)close(pfd[1]);
		return 1;
	}
	if (dup2_eintr(pfd[1], STDERR_FILENO) == -1) {
		(void)close(pfd[0]); (void)close(pfd[1]); (void)close(saved);
		fprintf(stderr, "FAIL: dup2 redirect %s\n", name);
		return 1;
	}
	(void)close(pfd[1]);
	errno = EDOM;
	void *ret = fn();
	int got_errno = errno;
	(void)fflush(stderr);
	restore_stderr_or_die(saved);

	char buf[512];
	size_t total = 0;
	while (total < sizeof(buf) - 1) {
		ssize_t n = read(pfd[0], buf + total, sizeof(buf) - 1 - total);
		if (n > 0) total += (size_t)n;
		else if (n < 0 && errno == EINTR) continue;
		else break;
	}
	buf[total] = '\0';
	(void)close(pfd[0]);
	char want[256];
	int wlen = snprintf(want, sizeof(want), "STUB: Montreal: %s (unimplemented)\n", name);
	int bad_line = wlen < 0 || (size_t)wlen >= sizeof(want) || strcmp(buf, want) != 0;
	int failures = (ret != NULL) + (got_errno != EDOM) + bad_line;
	if (failures) fprintf(stderr, "FAIL: stub %s ret=%p errno=%d stderr=%s\n", name, ret, got_errno, buf);
	return failures != 0;
}

static int check_closed_stderr_errno(void *handle) {
	(void)dlerror();
	void *sym = dlsym(handle, "MRLNeuralNetworkCreate");
	if (sym == NULL) { fprintf(stderr, "FAIL: missing MRLNeuralNetworkCreate\n"); return 1; }
	void *(*fn)(void) = (void *(*)(void))sym;
	(void)fflush(stderr);
	int saved = dup(STDERR_FILENO);
	if (saved < 0 || close(STDERR_FILENO) != 0) {
		if (saved >= 0) (void)close(saved);
		fprintf(stderr, "FAIL: setup closed-stderr\n");
		return 1;
	}
	errno = EXDEV;
	void *ret = fn();
	int got_errno = errno;
	restore_stderr_or_die(saved);
	if (ret != NULL || got_errno != EXDEV) {
		fprintf(stderr, "FAIL: closed-stderr ret=%p errno=%d (expected NULL/%d)\n", ret, got_errno, EXDEV);
		return 1;
	}
	return 0;
}

int main(int argc, char **argv) {
	const char *path = (argc > 1 && argv[1][0] != '\0') ? argv[1] : kDefaultPath;
	int failures = 0;
	(void)dlerror();
	void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (handle == NULL) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen(%s): %s\n", path, err != NULL ? err : "unknown");
		return 1;
	}
	(void)dlerror();
	void *anchor = dlsym(handle, "MRLNeuralNetworkErrorDomain");
	Dl_info info;
	if (anchor == NULL || dladdr(anchor, &info) == 0 || info.dli_fname == NULL ||
		!ends_with(info.dli_fname, "/Montreal")) {
		fprintf(stderr, "FAIL: dladdr check failed\n");
		failures++;
	} else {
		failures += check_macho(info.dli_fbase);
	}
	for (size_t i = 0; i < sizeof(kStrings) / sizeof(kStrings[0]); i++) {
		(void)dlerror();
		void *sym = dlsym(handle, kStrings[i].sym);
		if (sym == NULL) { fprintf(stderr, "FAIL: missing %s\n", kStrings[i].sym); failures++; continue; }
		CFStringRef val = *(const CFStringRef *)sym;
		if (val == NULL || CFGetTypeID(val) != CFStringGetTypeID() ||
			CFStringCompare(val, kStrings[i].value, 0) != kCFCompareEqualTo) {
			fprintf(stderr, "FAIL: constant %s mismatch\n", kStrings[i].sym);
			failures++;
		}
	}
	for (size_t i = 0; i < sizeof(kStubs) / sizeof(kStubs[0]); i++) {
		(void)dlerror();
		void *sym = dlsym(handle, kStubs[i]);
		if (sym == NULL) { fprintf(stderr, "FAIL: missing %s\n", kStubs[i]); failures++; continue; }
		failures += check_stub_capture((void *(*)(void))sym, kStubs[i]);
	}
	failures += check_closed_stderr_errno(handle);
	(void)dlerror();
	if (dlclose(handle) != 0) { fprintf(stderr, "FAIL: dlclose failed\n"); failures++; }
	if (failures != 0) { fprintf(stderr, "FAIL: montreal_test (%d failures)\n", failures); return 1; }
	printf("PASS: montreal_test (199 exports, 117 CFStrings, 82 stubs)\n");
	return 0;
}
