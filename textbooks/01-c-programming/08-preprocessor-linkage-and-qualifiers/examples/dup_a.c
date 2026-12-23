/* DELIBERATE LINK ERROR (`make demo-common`): two tentative definitions. */
int shared_count;

int read_a(void);
int main(void) { shared_count = 1; return read_a() == 1 ? 0 : 1; }
