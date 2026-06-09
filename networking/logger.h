#ifndef LOGGER_H
#define LOGGER_H

#include <stdbool.h>

// Starts the logger if RUDP_LOG=1 is set
void init_logger(const char* role);

// Closes the log file
void close_logger();

// Writes a formatted event to the log
void log_event(const char* format, ...);

#endif // LOGGER_H