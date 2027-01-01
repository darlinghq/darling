#ifndef PPC_CHECK_STRING_H
#define PPC_CHECK_STRING_H
void *memset(void *, int, __SIZE_TYPE__);
void *memcpy(void *, const void *, __SIZE_TYPE__);
__SIZE_TYPE__ strlen(const char *);
int memcmp(const void *, const void *, __SIZE_TYPE__);
int strcmp(const char *, const char *);
#endif
