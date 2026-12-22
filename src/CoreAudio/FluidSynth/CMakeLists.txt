project(FluidSynth)

# FluidSynth (LGPL-2.1-or-later, src/external/fluidsynth), the synthesizer behind the DLSSynth music
# device of the CoreAudio component. It is a private dylib of its own, /usr/lib/darling/libfluidsynth.dylib,
# so that it can be replaced as the LGPL asks. Its CMake build is not used: it looks for host
# libraries. Here it is built without audio and MIDI drivers, network, glib (it has a C++11 OS layer),
# libsndfile and readline; audio is rendered by the Audio Unit.
set(FLUIDSYNTH_SOURCE_DIR ${CMAKE_SOURCE_DIR}/src/external/fluidsynth)
if (NOT EXISTS ${FLUIDSYNTH_SOURCE_DIR}/gcem/include/gcem.hpp)
	message(FATAL_ERROR "src/external/fluidsynth/gcem is missing: run git submodule update --init --recursive")
endif ()

set(FLUIDSYNTH_VERSION_MAJOR 2)
set(FLUIDSYNTH_VERSION_MINOR 6)
set(FLUIDSYNTH_VERSION_MICRO 4)
set(FLUIDSYNTH_VERSION "${FLUIDSYNTH_VERSION_MAJOR}.${FLUIDSYNTH_VERSION_MINOR}.${FLUIDSYNTH_VERSION_MICRO}")
set(BUILD_SHARED_LIBS 1)
configure_file(${FLUIDSYNTH_SOURCE_DIR}/include/fluidsynth/version.h.in ${CMAKE_CURRENT_BINARY_DIR}/include/fluidsynth/version.h)
configure_file(${FLUIDSYNTH_SOURCE_DIR}/include/fluidsynth.cmake ${CMAKE_CURRENT_BINARY_DIR}/include/fluidsynth.h)

set(fluidsynth_sources
	gentables/fluid_ct2hz.cpp
	gentables/fluid_cb2amp.cpp
	gentables/fluid_concave.cpp
	gentables/fluid_convex.cpp
	gentables/fluid_pan.cpp
	gentables/fluid_interp_coeff.cpp
	gentables/fluid_interp_coeff_linear.cpp
	utils/fluid_conv.c
	utils/fluid_file.cpp
	utils/fluid_hash.c
	utils/fluid_list.c
	utils/fluid_ringbuffer.c
	utils/fluid_settings.c
	utils/fluid_sys.c
	utils/fluid_sys_cpp11.cpp
	sfloader/fluid_defsfont.c
	sfloader/fluid_dls.cpp
	sfloader/fluid_samplecache.c
	sfloader/fluid_sffile.c
	sfloader/fluid_sfont.c
	rvoice/fluid_adsr_env.c
	rvoice/fluid_chorus.c
	rvoice/fluid_iir_filter.c
	rvoice/fluid_iir_filter_impl.cpp
	rvoice/fluid_lfo.c
	rvoice/fluid_rev.cpp
	rvoice/fluid_rev_dattorro.cpp
	rvoice/fluid_rev_fdn.cpp
	rvoice/fluid_rev_freeverb.cpp
	rvoice/fluid_rev_lexverb.cpp
	rvoice/fluid_rvoice.c
	rvoice/fluid_rvoice_dsp.cpp
	rvoice/fluid_rvoice_event.c
	rvoice/fluid_rvoice_mixer.cpp
	synth/fluid_chan.c
	synth/fluid_event.c
	synth/fluid_gen.c
	synth/fluid_mod.c
	synth/fluid_synth.c
	synth/fluid_synth_monopoly.c
	synth/fluid_synth_write_int.cpp
	synth/fluid_tuning.c
	synth/fluid_voice.c
	midi/fluid_midi.c
	midi/fluid_midi_router.c
	midi/fluid_seq.c
	midi/fluid_seq_queue.cpp
	midi/fluid_seqbind.c
	midi/fluid_seqbind_notes.cpp
	drivers/fluid_adriver.c
	drivers/fluid_audio_convert.cpp
	drivers/fluid_mdriver.c
	bindings/fluid_cmd.c
	bindings/fluid_filerenderer.c
	bindings/fluid_ladspa.c
)
list(TRANSFORM fluidsynth_sources PREPEND "${FLUIDSYNTH_SOURCE_DIR}/src/")

set(DYLIB_INSTALL_NAME "/usr/lib/darling/libfluidsynth.dylib")
set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "${FLUIDSYNTH_VERSION}")
add_darling_library(fluidsynth ${fluidsynth_sources})
unset(DYLIB_INSTALL_NAME)
unset(DYLIB_COMPAT_VERSION)
unset(DYLIB_CURRENT_VERSION)

# config.h is the one next to this file, not one made by FluidSynth's build
target_include_directories(fluidsynth PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
	${CMAKE_CURRENT_BINARY_DIR}/include
	${FLUIDSYNTH_SOURCE_DIR}/include
	${FLUIDSYNTH_SOURCE_DIR}/src
	${FLUIDSYNTH_SOURCE_DIR}/src/bindings
	${FLUIDSYNTH_SOURCE_DIR}/src/drivers
	${FLUIDSYNTH_SOURCE_DIR}/src/midi
	${FLUIDSYNTH_SOURCE_DIR}/src/rvoice
	${FLUIDSYNTH_SOURCE_DIR}/src/sfloader
	${FLUIDSYNTH_SOURCE_DIR}/src/synth
	${FLUIDSYNTH_SOURCE_DIR}/src/utils
	${FLUIDSYNTH_SOURCE_DIR}/gcem/include
)
target_compile_options(fluidsynth PRIVATE -w -fvisibility=hidden "$<$<COMPILE_LANGUAGE:CXX>:-std=c++17>")
target_link_libraries(fluidsynth PRIVATE cxx system)
make_fat(fluidsynth)

install(TARGETS fluidsynth DESTINATION libexec/darling/usr/lib/darling)

# The ppc slice, for the music device of PowerPC programs (opt-in, see cmake/darling_ppc.cmake). The sound
# bank is little-endian; FluidSynth swaps it on a big-endian processor.
if (DARLING_PPC)
	set(fluidsynth_cxx_sources ${fluidsynth_sources})
	list(FILTER fluidsynth_cxx_sources INCLUDE REGEX "\\.cpp$")
	set_source_files_properties(${fluidsynth_cxx_sources} PROPERTIES PPC_COMPILE_FLAGS "-std=gnu++17")
	darling_ppc_library(fluidsynth
		SOURCES ${fluidsynth_sources}
		INCLUDE_DIRECTORIES
			${CMAKE_CURRENT_SOURCE_DIR}
			${CMAKE_CURRENT_BINARY_DIR}/include
			${FLUIDSYNTH_SOURCE_DIR}/include
			${FLUIDSYNTH_SOURCE_DIR}/src
			${FLUIDSYNTH_SOURCE_DIR}/src/bindings
			${FLUIDSYNTH_SOURCE_DIR}/src/drivers
			${FLUIDSYNTH_SOURCE_DIR}/src/midi
			${FLUIDSYNTH_SOURCE_DIR}/src/rvoice
			${FLUIDSYNTH_SOURCE_DIR}/src/sfloader
			${FLUIDSYNTH_SOURCE_DIR}/src/synth
			${FLUIDSYNTH_SOURCE_DIR}/src/utils
			${FLUIDSYNTH_SOURCE_DIR}/gcem/include
		COMPILE_OPTIONS -w -fvisibility=hidden
		OUTPUT_NAME fluidsynth
		INSTALL_NAME /usr/lib/darling/libfluidsynth.dylib
		COMPATIBILITY_VERSION 1.0.0
		CURRENT_VERSION ${FLUIDSYNTH_VERSION}
		LIBRARIES system cxx gcc_s_1
		STATIC_LIBGCC)
	darling_ppc_merge(fluidsynth fluidsynth)
endif ()

# The headers for the music device
set(FLUIDSYNTH_INCLUDE_DIRS
	${CMAKE_CURRENT_BINARY_DIR}/include
	${FLUIDSYNTH_SOURCE_DIR}/include
	PARENT_SCOPE)
