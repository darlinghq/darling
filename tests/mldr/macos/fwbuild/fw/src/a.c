#include "a.h"
int testfw_b(void);
int testfw_a(void) { return testfw_b() + TESTFW + A_OFFSET; }
