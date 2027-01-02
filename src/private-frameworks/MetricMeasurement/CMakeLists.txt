project(MetricMeasurement)

remove_sdk_framework(MetricMeasurement
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(MetricMeasurement
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/MetricMeasurement"
	PRIVATE
)

add_framework(MetricMeasurement
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/MXMSampleTag.m
		src/MXMSampleAttribute.m
		src/MXMSampleAttributeFilter.m
		src/MXMSampleFilter.m
		src/MXMSampleTagFilter.m
		src/MXMSample.m
		src/MXMClockSampleTag.m
		src/MXMOSSignpostSampleTag.m
		src/MXMUtilizationSampleTag.m
		src/MXMSampleData.m
		src/MXMMutableSampleData.m
		src/MXMMetric.m
		src/MXMCPUMetric.m
		src/MXMClockMetric.m
		src/MXMDiskMetric.m
		src/MXMMemoryMetric.m
		src/MXMOSSignpostMetric.m
		src/MXMInstrument.m
		src/MXMUnitCycle.m
		src/MXMUnitInstruction.m
		src/MXMUnitMemory.m
		src/MetricMeasurement.m

	DEPENDENCIES
		system
		objc
		Foundation
)
