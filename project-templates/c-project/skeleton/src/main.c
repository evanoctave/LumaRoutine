/**
 * @file main.c
 * @brief Command-line entry point. Usage: program [name]
 */
#include "greeting.h"

#include <stdio.h>
#include <stdlib.h>

/**
 * @brief Print a greeting for argv[1], or for the world when there is no argument.
 * @param argc number of entries in @p argv
 * @param argv program name followed by the arguments
 * @return EXIT_SUCCESS, or EXIT_FAILURE if the greeting could not be written whole
 */
int main(int argc, char **argv) {
    char text[128];

    if (!greeting_format(text, sizeof text, argc > 1 ? argv[1] : NULL)) {
        fputs("error: name is too long\n", stderr);
        return EXIT_FAILURE;
    }
    if (puts(text) == EOF) {
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
