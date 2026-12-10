# Host test of src/tools/codesign/signature.c (the reader behind `codesign -v` and `-d`): Apple's
# signatures in darlingserver's fixtures must read and verify, and adhoc-sign's must too

# OpenSSL::Crypto from src/buildtools is not visible here: imported targets belong to their directory
find_package(OpenSSL REQUIRED COMPONENTS Crypto)

add_executable(codesign-signature-check check_signature.c
	${CMAKE_CURRENT_SOURCE_DIR}/../signature.c
	${CMAKE_SOURCE_DIR}/src/buildtools/adhoc-sign.c)
target_compile_definitions(codesign-signature-check PRIVATE ADHOC_SIGN_LIBRARY)
target_include_directories(codesign-signature-check PRIVATE ${CMAKE_SOURCE_DIR}/src/external/cctools-port/cctools/include)
target_link_libraries(codesign-signature-check PRIVATE OpenSSL::Crypto)
add_test(NAME codesign_signature
	COMMAND codesign-signature-check ${CMAKE_SOURCE_DIR}/src/external/darlingserver/tests/fixtures/codesign)

add_executable(codesign-rules-check check_rules.c ${CMAKE_CURRENT_SOURCE_DIR}/../rules.c)
add_test(NAME codesign_rules COMMAND codesign-rules-check)
