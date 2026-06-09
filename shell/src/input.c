#include "shell.h"

/**
 * @brief Reads a line of input from stdin.
 *
 * Uses getline() to handle arbitrarily long lines. It is designed to be robust
 * against signals (like SIGINT) by retrying the read if it's interrupted.
 *
 * @return A dynamically allocated string containing the input line, or NULL on EOF.
 * The caller is responsible for freeing this memory.
 */
char* read_input() {
    char *line = NULL;
    size_t len = 0;
    ssize_t nread;

    // Loop to handle EINTR (interrupted system call), which can happen if a
    // signal arrives while getline is waiting for input.
    while ((nread = getline(&line, &len, stdin)) == -1) {
        if (errno == EINTR) {
            clearerr(stdin); // Clear the error flag and retry.
            continue;
        } else {
            // Any other error (or EOF) means we should stop.
            free(line);
            return NULL;
        }
    }

    return line;
}