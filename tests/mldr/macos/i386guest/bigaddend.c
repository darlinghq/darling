/* SPDX-License-Identifier: GPL-3.0-only */
/* i386 guest whose bound pointer plus its addend leaves 32 bits: the binder must refuse the image. */
extern int *__error(void);
extern void exit(int code);

void *big = (char *)__error + 0x70000000;

int main(void) { exit(big != 0); return 0; }
