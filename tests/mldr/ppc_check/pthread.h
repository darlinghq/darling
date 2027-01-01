// Hand-written, NOT the SDK's (see stdio.h): only the type that cfm_upp.h names in a struct; nothing of it is called by the objects.
#ifndef PPC_CHECK_PTHREAD_H
#define PPC_CHECK_PTHREAD_H
typedef struct { long sig; char opaque[40]; } pthread_mutex_t;  /* 44 bytes, as Darwin's 32-bit */
#endif
