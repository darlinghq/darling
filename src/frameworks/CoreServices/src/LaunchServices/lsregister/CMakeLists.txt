project(lsregister)

add_darling_executable(lsregister lsregister.c)
target_link_libraries(lsregister CoreServices CoreFoundation sqlite3 system)
install(TARGETS lsregister
	DESTINATION libexec/darling/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/LaunchServices.framework/Versions/A/Support)
