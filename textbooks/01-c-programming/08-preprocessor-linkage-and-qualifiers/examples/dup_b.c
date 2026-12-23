/* DELIBERATE: should have said `extern int shared_count;`. */
int shared_count;

int read_a(void);
int read_a(void) { return shared_count; }
