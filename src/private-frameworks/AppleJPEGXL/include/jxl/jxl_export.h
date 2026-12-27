/* Written for Darling in place of the file that CMake generate_export_header makes in upstream libjxl. */
#ifndef JXL_EXPORT_H
#define JXL_EXPORT_H
#define JXL_EXPORT __attribute__((visibility("default")))
#define JXL_NO_EXPORT __attribute__((visibility("hidden")))
#define JXL_DEPRECATED __attribute__((__deprecated__))
#endif
