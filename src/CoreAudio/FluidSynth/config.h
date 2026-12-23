// The configuration of the FluidSynth build for the Darling guest (CMakeLists.txt next to this file);
// it stands for the config.h that FluidSynth's own CMake build would write.
#ifndef CONFIG_H
#define CONFIG_H

/* SoundFont files are little-endian; the PowerPC slice swaps what it reads. */
#ifdef __BIG_ENDIAN__
#define WORDS_BIGENDIAN 1
#endif

#define DARWIN 1
#define OSAL_cpp11 1
#define HAVE_CXX_FILESYSTEM 1
#define ENABLE_NATIVE_DLS 1
#define SUPPORTS_VLA 1
#define STDC_HEADERS 1

#define HAVE_ERRNO_H 1
#define HAVE_FCNTL_H 1
#define HAVE_INTTYPES_H 1
#define HAVE_LIMITS_H 1
#define HAVE_MATH_H 1
#define HAVE_PTHREAD_H 1
#define HAVE_SIGNAL_H 1
#define HAVE_STDARG_H 1
#define HAVE_STDINT_H 1
#define HAVE_STDIO_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRINGS_H 1
#define HAVE_STRING_H 1
#define HAVE_SYS_MMAN_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_SYS_TIME_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_UNISTD_H 1
#define HAVE_COSF 1
#define HAVE_FABSF 1
#define HAVE_LOGF 1
#define HAVE_POWF 1
#define HAVE_SINF 1
#define HAVE_SQRTF 1

#define DEFAULT_SOUNDFONT ""
#define PACKAGE "fluidsynth"

#endif
