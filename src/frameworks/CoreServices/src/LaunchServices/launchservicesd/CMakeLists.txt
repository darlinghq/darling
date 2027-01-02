project(launchservicesd)

set(sources
	launchservicesd.m
	LSBundle.m
	LSDMachListener.m
	../LSDMach.c
)

add_darling_executable(launchservicesd ${sources})

target_link_libraries(launchservicesd system Foundation CoreFoundation CoreServices FMDB sqlite3 z)
install(TARGETS launchservicesd DESTINATION libexec/darling/System/Library/CoreServices)
install(FILES schema.sql RENAME launchservicesd-schema.sql DESTINATION libexec/darling/System/Library/Frameworks/CoreServices.framework/Versions/A/Resources)
install(FILES com.apple.coreservices.launchservicesd.plist DESTINATION libexec/darling/System/Library/LaunchDaemons)
install(FILES ../../../CoreTypes/Info.plist DESTINATION libexec/darling/System/Library/CoreServices/CoreTypes.bundle/Contents)

add_darling_executable(darling_desktop_apps desktop-apps.m ../LSDMach.c)
# darling/commpage_caps.h, for LSUnsupportedReason.h
target_include_directories(darling_desktop_apps PRIVATE ${CMAKE_SOURCE_DIR}/src/external/xnu/darling/include)
target_link_libraries(darling_desktop_apps system Foundation CoreFoundation CoreServices)
set_target_properties(darling_desktop_apps PROPERTIES OUTPUT_NAME desktop-apps)
install(TARGETS darling_desktop_apps DESTINATION libexec/darling/usr/libexec/darling)
