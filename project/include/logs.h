/* ============================================================
 * File: logs.h
 * Description: Header for the logging system.
 *
 * The log records everything important: connections, versions,
 * updates, errors. Each entry has: timestamp + client info + event.
 * Logs go to both the screen (stdout) and a log file.
 *
 * A mutex is used inside logs.c so that multiple threads can
 * call log_event() at the same time without their output mixing.
 * ============================================================ */

#ifndef LOGS_H
#define LOGS_H

#include <stdio.h>
#include <time.h>       /* time(), localtime(), strftime() for timestamps */
#include <pthread.h>    /* mutex to protect log writes from multiple threads */

/* ------------------------------------------------------------------
 * init_log()
 *
 * Must be called once at startup (before any threads are created).
 * Opens the log file at log_file_path for writing.
 * If the file doesn't exist, it will be created.
 *
 * Returns 0 on success, -1 on failure.
 * ------------------------------------------------------------------ */
int init_log(const char *log_file_path);

/* ------------------------------------------------------------------
 * log_event()
 *
 * Writes one log entry. Automatically prepends a timestamp.
 * Thread-safe: uses an internal mutex so multiple threads can call
 * this simultaneously without their lines getting mixed up.
 * ------------------------------------------------------------------ */
void log_event(const char *message);

/* ------------------------------------------------------------------
 * close_log()
 *
 * Closes the log file. 
 * Call this when the program is about to exit.
 * ------------------------------------------------------------------ */
void close_log(void);

#endif /* LOGS_H */