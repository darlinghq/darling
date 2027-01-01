/* SPDX-License-Identifier: GPL-3.0-only */
/* Included by launcher/prefix_account.c only in the unit test build (-DPFX_TEST_SEAMS): the calls the test replaces. The
 * functions are defined in prefix_account_unit.c; by default they call the real ones. */
#ifndef PFX_TEST_SEAMS_H
#define PFX_TEST_SEAMS_H
unsigned pfx_t_rand32(void);
#define PFX_RAND32() pfx_t_rand32()
#endif
