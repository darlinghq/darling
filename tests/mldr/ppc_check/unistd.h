// Hand-written, NOT the SDK's (see stdio.h)
#ifndef PPC_CHECK_UNISTD_H
#define PPC_CHECK_UNISTD_H
int pipe(int[2]);
int close(int);
long read(int, void *, __SIZE_TYPE__);
long write(int, const void *, __SIZE_TYPE__);
#endif
