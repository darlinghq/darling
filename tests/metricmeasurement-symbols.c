// Copyright (C) 2026 Lubos Dolezel
//
// A program that imports these names must be able to load: /System/Library/PrivateFrameworks/MetricMeasurement.framework/Versions/A/MetricMeasurement exports the functions and data below,
// defines the classes, and the string constants have the values observed on macOS 26.7.3.
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static const char *const functions[] = { NULL };
static const char *const classes[] = {
    "MXMSampleTag",
    "MXMSampleAttribute",
    "MXMSampleAttributeFilter",
    "MXMSampleFilter",
    "MXMSampleTagFilter",
    "MXMSample",
    "MXMClockSampleTag",
    "MXMOSSignpostSampleTag",
    "MXMUtilizationSampleTag",
    "MXMSampleData",
    "MXMMutableSampleData",
    "MXMMetric",
    "MXMCPUMetric",
    "MXMClockMetric",
    "MXMDiskMetric",
    "MXMMemoryMetric",
    "MXMOSSignpostMetric",
    "MXMInstrument",
    "MXMUnitCycle",
    "MXMUnitInstruction",
    "MXMUnitMemory",
    NULL
};
static const char *const strings[][2] = {
    {"MXMInstrumentOptionEnableParallelizedSampling", "com.apple.metricmeasurement.instrument.options.EnableThreadParallelization"},
    {"MXMInstrumentOptionIterationCount", "com.apple.metricmeasurement.instrument.options.IterationCount"},
    {"MXMInstrumentOptionPerfdataEnabled", "com.apple.metricmeasurement.instrument.options.PerfdataEnabled"},
    {"MXMInstrumentOptionPerfdataTestName", "com.apple.metricmeasurement.instrument.options.PerfdataTestName"},
    {"MXMInstrumentOptionPerformanceTraceConfigurations", "com.apple.metricmeasurement.instrument.options.PerformanceTraceConfigurations"},
    {"MXMInstrumentOptionPerformanceTraceEnabled", "com.apple.metricmeasurement.instrument.options.PerformanceTraceEnabled"},
    {"MXMInstrumentOptionQuiesceCpuIdlePercent", "com.apple.metricmeasurement.instrument.options.QuiesceCpuIdlePercent"},
    {"MXMInstrumentOptionQuiesceCpuIdleTimeLimit", "com.apple.metricmeasurement.instrument.options.QuiesceCpuIdleTimeLimit"},
    {"MXMInstrumentOptionScheduleKickOffOnNewThread", "com.apple.metricmeasurement.instrument.options.ScheduleKickOffOnNewThread"},
    {"MXMAttributeNameOSSignpostName", "os_signpost name"},
    {"MXMAttributeNameProcessIdentifier", "Process Identifier"},
    {NULL, NULL}
};

int main(void)
{
    void *library = dlopen("/System/Library/PrivateFrameworks/MetricMeasurement.framework/Versions/A/MetricMeasurement", RTLD_NOW);
    int failures = 0;

    if (!library) {
        fprintf(stderr, "FAIL: %s\n", dlerror());
        return 1;
    }
    for (size_t i = 0; i < sizeof functions / sizeof *functions; i++) {
        if (functions[i] && !dlsym(library, functions[i])) {
            fprintf(stderr, "FAIL: %s is not exported\n", functions[i]);
            failures++;
        }
    }
    for (size_t i = 0; i < sizeof classes / sizeof *classes; i++) {
        if (classes[i] && !objc_getClass(classes[i])) {
            fprintf(stderr, "FAIL: class %s is not defined\n", classes[i]);
            failures++;
        }
    }
    for (size_t i = 0; i < sizeof strings / sizeof *strings; i++) {
        CFStringRef *symbol = strings[i][0] ? dlsym(library, strings[i][0]) : NULL;
        char buffer[256] = "";

        if (!strings[i][0]) {
            continue;
        }
        if (!symbol || !*symbol || !CFStringGetCString(*symbol, buffer, sizeof buffer, kCFStringEncodingUTF8) || strcmp(buffer, strings[i][1]) != 0) {
            fprintf(stderr, "FAIL: %s is missing or has the wrong value (%s)\n", strings[i][0], buffer);
            failures++;
        }
    }
    if (failures == 0) {
        puts("PASS");
    }
    return failures ? 1 : 0;
}
