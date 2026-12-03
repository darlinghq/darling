set(CarbonCore_SRCS
	Aliases.cpp
	CoreEndian.cpp
	Multiprocessing.cpp
	Threads.cpp
	TextUtils.cpp
	StringCompare.cpp
	MacMemory.cpp
	MacLocales.cpp
	UnicodeUtilities.cpp
	Script.cpp
	UnicodeConverter.cpp
	Gestalt.cpp
	CodeFragments.cpp
	FileManager.cpp
	FileManagerHFS.cpp
	DateTimeUtils.cpp
	FixMath.cpp
	MathLib.cpp
	ToolUtils.cpp
	OSUtils.cpp
	Math64.cpp
	DriverSynchronization.cpp
	DriverServices.cpp
	Components.cpp
	Timer.cpp
	TextCommon.cpp
	TextEncodingConverter.cpp
	ComponentManager.cpp
	Files.cpp
	Resources.cpp
	ResourcesImpl.cpp
	MacErrors.cpp
	UserBreak.cpp
	Debugging.cpp
	CoreServicesPriv.cpp
	BackupCore.c
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "945.0.0")

set(SUBFRAMEWORK_VERSION "A")

generate_sdk_subframework(CarbonCore
	BASE_PATH ${coreservices_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "../../include/CarbonCore"
)

add_framework(CarbonCore
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "CoreServices"

	SOURCES 
		${CarbonCore_SRCS}
	RESOURCES
		Info.plist Info.plist
	
	DEPENDENCIES
		CoreFoundation
		Foundation
		system
		cxx
		icucore
		iconv
)
