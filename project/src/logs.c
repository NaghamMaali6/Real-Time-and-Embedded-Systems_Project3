/* ============================================================
 * File: logs.c
 * Description: Logging implementation.
 *
 * Key design: a mutex (log_mutex) protects the log file from
 * being written by two threads at the same time (PTHREAD_MUTEX_INITIALIZER)
 * ============================================================ */

#include "logs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>  /* For time functions */
#include <pthread.h>

/* The open log file handle. NULL means the log is not initialized. */
static FILE *log_fp = NULL;

/* Mutex to prevent two threads from writing to the log at the same time */
static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;  // Initialize the mutex at declaration time

/* ------------------------------------------------------------------
 * init_log()
 *
 * Opens the log file for appending ("a" mode means we don't overwrite
 * old logs when the server restarts).
 * ------------------------------------------------------------------ */
int init_log(const char *log_file_path)
{
    /* Lock the mutex before touching the shared log_fp pointer */
    pthread_mutex_lock(&log_mutex);

    /* Open the file in append mode so old logs are preserved */
    log_fp = fopen(log_file_path, "a");

    pthread_mutex_unlock(&log_mutex);  /* Always unlock after locking */

    if ( log_fp == NULL ) 
    {
        perror("init_log(): fopen() failed");  // Log the error to stderr since we can't log to the file
        return -1;
    }

    return 0;
}

/* ------------------------------------------------------------------
 * log_event()
 *
 * Writes one line to both the terminal and the log file.
 * Format: [YYYY-MM-DD HH:MM:SS] <message>
 *
 * Thread-safe because we lock the mutex before writing.
 * ------------------------------------------------------------------ */
void log_event(const char *message)
{
    time_t now;         /* Current time as raw seconds since epoch */
    struct tm *tm_info;     /* Broken-down time (year, month, day, etc.) */
    char timestamp[32]; /* Formatted timestamp string */

    /* Get current time */
    time(&now);
    tm_info = localtime(&now);

    /* Format: "2026-06-01 14:23:05" */
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", tm_info);

    /* Lock the mutex so only one thread writes at a time */
    /* pthread_mutex_lock(&count_mutex); */
    pthread_mutex_lock(&log_mutex);

    /* Print to terminal so we can see events live */
    printf("[%s] %s\n", timestamp, message);
    fflush(stdout);  /* Force it to appear on screen immediately */

    /* Also write to the log file if it's open */
    if ( log_fp != NULL ) 
    {
        fprintf(log_fp, "[%s] %s\n", timestamp, message);
        fflush(log_fp);  /* Force write to disk (important for crash safety) */
    }

    pthread_mutex_unlock(&log_mutex);  // Unlock the mutex after we're done writing
}

/* ------------------------------------------------------------------
 * close_log()
 * ------------------------------------------------------------------ */
void close_log(void)
{
    pthread_mutex_lock(&log_mutex);  // Lock the mutex before touching the shared log_fp pointer

    if ( log_fp != NULL ) 
    {
        fclose(log_fp);  // Close the log file
        log_fp = NULL;
    }

    pthread_mutex_unlock(&log_mutex);  // Unlock the mutex after we're done
}