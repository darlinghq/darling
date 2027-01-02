# Guest tests of the Metal framework, from darling-metal's test/guest, run by ctest in a prefix.
# A test that finds no Metal device and can tell so exits with 77.
set(metal_tests
	argument_buffer_reflection_air
	argument_encoder
	blit_texture_copies
	capture_api
	command_buffer_gpu_timing
	compute_stage_region
	dynamic_libraries
	encoder_compatibility
	function_stitching
	imageblock_api
	imageblock_slices
	indirect_command_buffer
	integer_saturation64
	library_file
	log_state_descriptor
	mesh_shader
	metal_layer_hidden_pacing
	mtl4_argument_table_descriptor
	mtl4_render_pass_descriptor
	msl_pixel_sampler
	msl_struct_opaque_members
	normalized_packing
	old_api_declarations
	pixel_features
	tessellation
	texture_atomics
	texture_loader_cube
	texture_sampler_arrays
	texture_creation_busy_queue
	tile_functions

	events_fences heaps mtl_sim_implementation texture_buffer_source)

set(metal_dir "${CMAKE_SOURCE_DIR}/src/external/metal")
set(metal_data "${CMAKE_CURRENT_BINARY_DIR}/data")

# the bytes of a file as a C array, in a header some of the programs include
function(darling_metal_test_header name file)
	file(READ "${file}" bytes HEX)
	string(LENGTH "${bytes}" length)
	math(EXPR length "${length} / 2")
	string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${bytes}")
	file(WRITE "${metal_data}/${name}.h.in" "unsigned char ${name}[] = {${bytes}};\nunsigned int ${name}_len = ${length};\n")
	configure_file("${metal_data}/${name}.h.in" "${metal_data}/${name}.h" COPYONLY)
	set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${file}")
endfunction()
darling_metal_test_header(old_api_stage_region_metallib "${metal_dir}/deps/indium/test/stage-in-region/stage-in-region.metallib")
darling_metal_test_header(old_api_argbuf_metallib "${metal_dir}/deps/indium/test/reflection-types/argbuf.metallib")

# libraries that programs load from their own directory
foreach (file IN ITEMS dynlib-main dynlib-lib mesh stitch)
	configure_file("${metal_dir}/test/guest/${file}.metallib" "${CMAKE_CURRENT_BINARY_DIR}/${file}.metallib" COPYONLY)
endforeach()
configure_file("${metal_dir}/test/guest/dynlib-lib.metallib" "${CMAKE_CURRENT_BINARY_DIR}/dynlib.metallib" COPYONLY)

foreach (name IN LISTS metal_tests)
	set(source "${metal_dir}/test/guest/${name}.m")
	if (name STREQUAL "pixel_features")
		set(source "${metal_dir}/test/guest/${name}.mm")
	endif()
	add_darling_executable(metal_${name}_test "${source}")
	target_include_directories(metal_${name}_test PRIVATE "${metal_data}")
	target_compile_options(metal_${name}_test PRIVATE
		-fno-objc-arc -Wno-deprecated-declarations -Wno-nullability-completeness)
	target_link_libraries(metal_${name}_test system objc Foundation Metal)
	if (name MATCHES "^(texture_creation_busy_queue|mtl_sim_implementation)$")
		target_link_libraries(metal_${name}_test IOSurface)
	elseif (name MATCHES "^(imageblock_api|imageblock_slices|normalized_packing|tile_functions)$")
		target_link_libraries(metal_${name}_test CoreVideo IOSurface IOKit)
	elseif (name STREQUAL "command_buffer_gpu_timing")
		target_link_libraries(metal_${name}_test QuartzCore)
	elseif (name STREQUAL "metal_layer_hidden_pacing")
		target_link_libraries(metal_${name}_test AppKit QuartzCore)
	elseif (name STREQUAL "texture_loader_cube")
		target_link_libraries(metal_${name}_test AppKit CoreGraphics ImageIO MetalKit ModelIO)
	endif()

	set(arguments "")
	if (name STREQUAL "library_file")
		# the directory it writes its library file into
		set(arguments /private/tmp)
	elseif (name STREQUAL "tessellation")
		# the guest sees the host's files under /Volumes/SystemRoot
		set(arguments "/Volumes/SystemRoot${metal_dir}/deps/indium/test/tessellation/tess.metallib")
	elseif (name STREQUAL "texture_atomics")
		set(arguments "/Volumes/SystemRoot${metal_dir}/deps/indium/test/texture-atomics/texture-atomics-3.2.metallib")
	endif()
	set(runner "")
	if (name STREQUAL "metal_layer_hidden_pacing")
		set(runner sh "${CMAKE_SOURCE_DIR}/tests/src/with-display.sh")
	endif()
	add_test(NAME metal_${name}
		COMMAND ${runner} $<TARGET_FILE:darling> exec $<TARGET_FILE:metal_${name}_test> ${arguments})
	set_tests_properties(metal_${name} PROPERTIES TIMEOUT 90 SKIP_RETURN_CODE 77)
endforeach()

# Metal Performance Shaders: further guest programs of darling-metal, one per architecture
if (TARGET MetalPerformanceShaders)
	foreach (name IN ITEMS mps_cnn1 mps_cnn1_api mps_cnn2 mps_cnn2_api mps_core mps_filters mps_filters_surface
			mps_graph mps_graph_api mps_image_add mps_image_area_max mps_image_gaussian_blur mps_image_gaussian_pyramid
			mps_image_guided_filter mps_image_histogram mps_image_scale mps_image_tent mps_matrix_kernels
			mps_matrix_multiply mps_measured mps_ndarray mps_ndarray_kernel_surface mps_ndarray_kernels mps_ray mps_rnn
			mps_rnn_api)
		foreach (arch IN ITEMS x86_64 i386 arm64)
			if (NOT "${arch}" IN_LIST DARLING_ARCHS)
				continue()
			endif()
			set(target ${name}_${arch})
			add_darling_executable(${target} ARCHS ${arch} SOURCES "${CMAKE_SOURCE_DIR}/src/external/metal/test/guest/${name}.m")
			target_link_libraries(${target} system objc Foundation Metal MetalPerformanceShaders)
			# The tests name their own functions check(), which AssertMacros.h would take over.
			target_compile_definitions(${target} PRIVATE __ASSERT_MACROS_DEFINE_VERSIONS_WITHOUT_UNDERSCORES=0)
			target_compile_options(${target} PRIVATE -fno-objc-arc)
			add_test(NAME ${target} COMMAND $<TARGET_FILE:darling> exec $<TARGET_FILE:${target}>)
			set_tests_properties(${target} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
		endforeach()
	endforeach()
endif()

# MPSImageConversion with a colour conversion, from darling-metal's test/mps-image-conversion
if (TARGET MetalPerformanceShaders AND EXISTS "${CMAKE_SOURCE_DIR}/src/external/metal/test/mps-image-conversion/main.m")
	foreach (arch IN ITEMS x86_64 i386)
		if (NOT "${arch}" IN_LIST DARLING_ARCHS)
			continue()
		endif()
		set(target mps_image_conversion_${arch})
		add_darling_executable(${target} ARCHS ${arch} SOURCES "${CMAKE_SOURCE_DIR}/src/external/metal/test/mps-image-conversion/main.m")
		target_link_libraries(${target} system objc Foundation Metal MetalPerformanceShaders CoreGraphics)
		target_compile_definitions(${target} PRIVATE __ASSERT_MACROS_DEFINE_VERSIONS_WITHOUT_UNDERSCORES=0)
		target_compile_options(${target} PRIVATE -fno-objc-arc)
		add_test(NAME ${target} COMMAND $<TARGET_FILE:darling> exec $<TARGET_FILE:${target}>)
		set_tests_properties(${target} PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77)
	endforeach()
endif()
