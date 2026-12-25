/* SPDX-License-Identifier: GPL-3.0-only */
/* Darwin terminal requests: TIOCGWINSZ is _IOR('t', 104, struct winsize), TIOCGETA is _IOR('t', 19, struct termios). */
#define TIOCGWINSZ 0x40087468
#if defined(__ppc__) || defined(__powerpc__) || defined(__i386__)
#define TIOCGETA 0x402c7413
#else
#define TIOCGETA 0x40487413
#endif
