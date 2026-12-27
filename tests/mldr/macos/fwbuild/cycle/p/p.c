int q_back(int);
int p_fn(int x) { return x ? q_back(x - 1) : 0; }
int p_other(void) { return 1; }
