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
