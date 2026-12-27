project(libAccessibility)

set(DYLIB_INSTALL_NAME "/usr/lib/libAccessibility.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

add_darling_library(libAccessibility SHARED
	src/Accessibility.m
	src/AccessibilityNotifications.c
	src/AccessibilitySettings.m
	src/AccessibilitySupportOverrides.m
	src/AXDefaultsObserverPostDarwinNotificationAction.m
	src/AXDefaultsObserverExecuteBlockNotificationAction.m
	src/AXSupportDefaultsObserver.m
)
make_fat(libAccessibility)
# The headers are private to this library and stay out of the SDK: <Accessibility/...> there is the public
# framework. BEFORE, or framework-include/Accessibility would supply Accessibility.h instead.
target_include_directories(libAccessibility BEFORE PRIVATE include)
# The target is named apart from Accessibility.framework's; the file is still libAccessibility.dylib
set_target_properties(libAccessibility PROPERTIES OUTPUT_NAME "Accessibility")
target_link_libraries(libAccessibility system objc Foundation)
install(TARGETS libAccessibility DESTINATION libexec/darling/usr/lib)
