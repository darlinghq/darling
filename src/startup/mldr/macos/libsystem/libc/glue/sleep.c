// SPDX-License-Identifier: GPL-3.0-only
// usleep over nanosleep; sleep is in glue.c.
#ifdef __aarch64__ // only the arm64 libSystem exports it
struct ts { long sec, nsec; };

extern int nanosleep(const struct ts *, struct ts *);

int usleep(unsigned us)
{
	struct ts t = { us / 1000000, (long)(us % 1000000) * 1000 };
	return nanosleep(&t, 0);
}
#endif
