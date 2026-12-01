/* ============================================================
 * File: threads.h
 * Description: Header for POSIX thread management.
 *              Defines the data structure passed to each client thread,
 *              and declares the thread handler function.
 * ============================================================ */

#ifndef THREADS_H   /* Guard against double-inclusion */
#define THREADS_H

#include <pthread.h>    /* pthread_t, pthread_create(), pthread_mutex_t, etc. */
#include "network.h"    /* For BUFFER_SIZE, send_message(), etc. */

/* ------------------------------------------------------------------
 * ClientThreadArgs
 *
 * When the server creates a new thread for a client, it needs to pass
 * two pieces of information into the thread:
 *   - the socket to talk to that client (client_sock)
 *   - the client's IP address string for logging (client_ip)
 *
 * We pack both into this struct and pass a pointer to it via
 * pthread_create()'s void* argument 
 * do_loop(void* data) pattern where *((int*)data) extracts the int).
 * ------------------------------------------------------------------ */
typedef struct {
    int  client_sock;          /* The file descriptor for THIS client's socket  */
    char client_ip[64];        /* The IP address string of the client, e.g. "127.0.0.1" */
} ClientThreadArgs;

/* ------------------------------------------------------------------
 * handle_client()
 *
 * This is the function each new thread runs.
 * Signature is void* func(void*) which is what pthread_create() expects.
 *
 * Inside:
 *   1. Receive client version number
 *   2. Compare with server's latest version
 *   3. Send UPDATE_AVAILABLE or UP_TO_DATE
 *   4. If update needed, call send_file()
 *   5. Close the client socket and exit the thread
 *
 * The void* arg is actually a ClientThreadArgs* (cast inside the function)
 * ------------------------------------------------------------------ */
void *handle_client(void *arg);

#endif /* THREADS_H */