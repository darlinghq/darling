project(lsregister)

add_darling_executable(lsregister lsregister.c)
target_link_libraries(lsregister CoreServices CoreFoundation sqlite3 system)
install(TARGETS lsregister
	DESTINATION libexec/darling/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/LaunchServices.framework/Versions/A/Support)

# Scripts call it by its path through the link at the top of the framework
include(InstallSymlink)
InstallSymlink("Versions/Current/Support"
	"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/LaunchServices.framework/Support")
