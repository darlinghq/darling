# Copyright (C) 2027 Lubos Dolezel

add_darling_executable(darling-authentication-agent main.m LAHost.m LARequest.c)
target_compile_options(darling-authentication-agent PRIVATE -nostdinc)
target_include_directories(darling-authentication-agent PRIVATE
	${CMAKE_SOURCE_DIR}/src/frameworks/LocalAuthentication/include
	${CMAKE_SOURCE_DIR}/src/frameworks/LocalAuthentication/src)
target_link_libraries(darling-authentication-agent AppKit Foundation objc darling_dbus_loader)

install(TARGETS darling-authentication-agent DESTINATION libexec/darling/usr/libexec)
install(FILES org.darlinghq.darling.local-authentication.plist
	DESTINATION libexec/darling/System/Library/LaunchAgents)
install(FILES org.darlinghq.darling.authenticate-user.policy
	DESTINATION ${CMAKE_INSTALL_DATADIR}/polkit-1/actions)
