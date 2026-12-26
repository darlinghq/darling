// SPDX-License-Identifier: GPL-3.0-only
// sleep and usleep over nanosleep. There are no signals, so a sleep is never cut short and sleep returns 0.
struct ts { long sec, nsec; };

extern int nanosleep(const struct ts *, struct ts *);

unsigned sleep(unsigned s)
{
	struct ts t = { s, 0 };
	return nanosleep(&t, 0) ? s : 0;
}

int usleep(unsigned us)
{
	struct ts t = { us / 1000000, (long)(us % 1000000) * 1000 };
	return nanosleep(&t, 0);
}
