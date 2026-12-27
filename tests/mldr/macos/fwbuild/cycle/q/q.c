int p_fn(int);
int q_back(int x) { return x + p_fn(x); }
int q_fn(int x) { return p_fn(x); }
