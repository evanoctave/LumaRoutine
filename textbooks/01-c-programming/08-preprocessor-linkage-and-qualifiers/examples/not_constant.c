/* DELIBERATELY DOES NOT COMPILE (`make demo-const`): in C a const object is not
 * a constant expression. */
static const int table_len = 4;
static int table[table_len];

int first(void) { return table[0]; }
