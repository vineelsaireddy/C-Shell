#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>
#include <stdarg.h> // For va_list
#include "logger.h"

static FILE* log_file = NULL;

void init_logger(const char* role) {
    const char* log_env = getenv("RUDP_LOG");

    // Only log if the environment variable is set to "1"
    if (log_env && strcmp(log_env, "1") == 0) {
        char filename[20];
        snprintf(filename, sizeof(filename), "%s_log.txt", role);
        log_file = fopen(filename, "w");
        if (log_file == NULL) {
            perror("fopen log file");
        }
    }
}

void close_logger() {
    if (log_file) {
        fclose(log_file);
        log_file = NULL;
    }
}

void log_event(const char* format, ...) {
    if (!log_file) {
        return;
    }

    // Get time with microsecond precision for the timestamp
    char time_buffer[40];
    struct timeval tv;
    gettimeofday(&tv, NULL);
    strftime(time_buffer, sizeof(time_buffer), "%Y-%m-%d %H:%M:%S", localtime(&tv.tv_sec));

    fprintf(log_file, "[%s.%06ld] [LOG] ", time_buffer, tv.tv_usec);

    // Handle variable arguments like printf
    va_list args;
    va_start(args, format);
    vfprintf(log_file, format, args);
    va_end(args);

    fprintf(log_file, "\n");
    fflush(log_file); // Write to disk right away
}