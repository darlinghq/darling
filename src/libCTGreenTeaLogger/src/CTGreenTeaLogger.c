/*
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Minimal clean-room stub for libCTGreenTeaLogger.dylib.
 * All signatures and default return values/pointers are GUESS values chosen
 * to unblock dyld loading and symbol binding without fabricating logger state
 * or linking unnecessary frameworks.
 */

#include <stddef.h>

#define CT_GREEN_TEA_EXPORT __attribute__((visibility("default")))

/* Exported by libsystem_trace.dylib as _os_log_default (C identifier). */
struct os_log_s;
extern struct os_log_s _os_log_default;

CT_GREEN_TEA_EXPORT void *ct_green_tea_logger_create(void);
CT_GREEN_TEA_EXPORT void *ct_green_tea_logger_create_static(void);
CT_GREEN_TEA_EXPORT void ct_green_tea_logger_destroy(void *logger);
CT_GREEN_TEA_EXPORT int ct_green_tea_logging_enabled(void);
CT_GREEN_TEA_EXPORT struct os_log_s *getCTGreenTeaOsLogHandle(void);

CT_GREEN_TEA_EXPORT void *ct_green_tea_logger_create(void)
{
	return NULL;
}

CT_GREEN_TEA_EXPORT void *ct_green_tea_logger_create_static(void)
{
	return NULL;
}

CT_GREEN_TEA_EXPORT void ct_green_tea_logger_destroy(void *logger)
{
	(void)logger;
}

CT_GREEN_TEA_EXPORT int ct_green_tea_logging_enabled(void)
{
	return 0;
}

CT_GREEN_TEA_EXPORT struct os_log_s *getCTGreenTeaOsLogHandle(void)
{
	return &_os_log_default;
}

CT_GREEN_TEA_EXPORT const void *kCTGreenTeaMessageDeleteLoggingFormat = NULL;
CT_GREEN_TEA_EXPORT const void *kCTGreenTeaMessageReadLoggingFormat = NULL;
CT_GREEN_TEA_EXPORT const void *kCTGreenTeaMessageTransmitLoggingFormat = NULL;
CT_GREEN_TEA_EXPORT const void *kCTGreenTeaPhoneNumberTransmitLoggingFormat = NULL;
