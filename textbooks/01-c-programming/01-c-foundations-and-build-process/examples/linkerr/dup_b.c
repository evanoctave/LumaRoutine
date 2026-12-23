/* examples/linkerr/dup_b.c - DELIBERATELY WRONG together with dup_a.c ("make link-errors").
 *
 * The fix is to keep ONE definition and turn this one into a declaration:
 *     extern int error_count;
 * normally by putting that declaration in a header both files include.
 */
int error_count = 0; /* definition #2 of the same external name: the linker rejects this */

void log_error(void)
{
    error_count++;
}
