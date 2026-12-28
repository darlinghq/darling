# Guest tests of the Metal framework, from darling-metal's test/guest, run by ctest in a prefix.
# A test that finds no Metal device and can tell so exits with 77.
set(metal_tests
	argument_encoder
	blit_texture_copies
	function_stitching
	indirect_command_buffer
	library_file
	log_state_descriptor
	mtl4_argument_table_descriptor
	mtl4_render_pass_descriptor
	msl_pixel_sampler
	msl_struct_opaque_members
	texture_sampler_arrays
	texture_creation_busy_queue
)

foreach (name IN LISTS metal_tests)
	add_darling_executable(metal_${name}_test "${CMAKE_SOURCE_DIR}/src/external/metal/test/guest/${name}.m")
	target_compile_options(metal_${name}_test PRIVATE
		-fno-objc-arc -Wno-deprecated-declarations -Wno-nullability-completeness)
	target_link_libraries(metal_${name}_test system objc Foundation Metal)
	if (name STREQUAL "texture_creation_busy_queue")
		target_link_libraries(metal_${name}_test IOSurface)
	endif()

	set(arguments "")
	if (name STREQUAL "library_file")
		# the directory it writes its library file into
		set(arguments /private/tmp)
	endif()
	add_test(NAME metal_${name}
		COMMAND $<TARGET_FILE:darling> exec $<TARGET_FILE:metal_${name}_test> ${arguments})
	set_tests_properties(metal_${name} PROPERTIES TIMEOUT 90 SKIP_RETURN_CODE 77)
endforeach()
