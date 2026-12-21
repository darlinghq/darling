project(GPURawCounter)

remove_sdk_framework(GPURawCounter
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(GPURawCounter
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/GPURawCounter"
	PRIVATE
)

add_framework(GPURawCounter
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/GPURawCounterSelect.m
		src/GPURawCounterSourceTriggerSelect.m
		src/GPURawCounter.m

	DEPENDENCIES
		system
		objc
		Foundation
)
