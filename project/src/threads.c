/* ============================================================
 * File: threads.c
 * Description: The function that runs inside each client's thread.
 *
 * Design choice: We use one thread per client (pthread_create in server.c).
 * This matches the project requirement: "no client should wait for another".
 *
 * Thread model:
 *   pthread_create(&tid, NULL, handle_client, (void*)args);
 *   pthread_detach(tid);  <-- so thread cleans itself up, no join needed
 *
 * Mutex is used to protect reading the global "latest_version" variable and writing to the log file, since multiple threads share these.
 * ============================================================ */

#include "threads.h"  
#include "logs.h"       /* log_event() for recording what happens */
#include "network.h"    /* send_message(), send_file(), receive_message() */
#include "graphics.h"       /* update_display_status() to update the OpenGL display */
#include <pthread.h>    /* pthread functions */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* ------------------------------------------------------------------
 * Shared global: latest_version
 *
 * This variable is read by every client thread.
 * It is set once at server startup from the config file.
 * We protect it with a mutex so reads are safe even if it were
 * ever updated at runtime.
 *
 * 'extern' means the actual variable is declared in server.c
 * ------------------------------------------------------------------ */
extern int latest_version;
extern char update_file_path[256];

extern int active_clients;
extern pthread_mutex_t active_clients_mutex;

extern char auth_username[64];
extern char auth_password[64];


static void client_disconnect_cleanup(int client_sock) 
{
    int clients_now;  // Local variable to hold the updated client count for display update

    close(client_sock);  // Close the client's socket to free resources

    pthread_mutex_lock(&active_clients_mutex);  // Lock the mutex to safely update the active client count

    if (active_clients > 0)  // Sanity check to prevent negative count
        active_clients--;

    clients_now = active_clients;  // Store the updated client count in a local variable for display update

    pthread_mutex_unlock(&active_clients_mutex); // Unlock the mutex after updating the count

    update_display_status(clients_now, latest_version, "Client disconnected");  // Update the display with the new client count and a message about disconnection
}

/* ------------------------------------------------------------------
 * handle_client()
 *
 * This is the thread function. pthread_create() calls it.
 * The argument 'arg' is actually a ClientThreadArgs* that server.c
 * allocated with malloc() before calling pthread_create().
 *
 * pattern: int me = *((int*)data);  -- here we do: args = (ClientThreadArgs*)arg;
 *
 * We must free(args) at the end because server.c malloc'd it.
 * ------------------------------------------------------------------ */
void *handle_client(void *arg)
{
    /* Cast the void* argument back to our struct type */
    ClientThreadArgs *args = (ClientThreadArgs *) arg;

    int client_sock = args->client_sock;   /* This thread's client socket */
    char client_ip[64];                     /* Copy of client IP for logging */
    char version_buf[VERSION_SIZE];         /* Buffer to receive version string */
    int client_version;                    /* Parsed version number from client */
    int server_version;                    /* Local copy of latest_version */
    char log_msg[256];                      /* Buffer for log messages */
    pthread_t my_tid;                        /* This thread's own ID */
    char username[64];
    char password[64];

    /* Get this thread's ID so we can include it in log messages */
    my_tid = pthread_self();

    /* Copy the IP string from the argument struct */
    strncpy(client_ip, args->client_ip, sizeof(client_ip) - 1);
    client_ip[sizeof(client_ip) - 1] = '\0';

    /* Now free the argument struct - server.c malloc'd it for us */
    free(args);

    /* --- Log: a thread started for this client --- */
    snprintf(log_msg, sizeof(log_msg),
             "[Thread %lu] Started handling client %s", (unsigned long)my_tid, client_ip);
    log_event(log_msg);

    /* -------------------------------------------------------
     * Step 1: Receive the client's current version number.
     * The client sends a plain integer as text, e.g. "2"
     * ------------------------------------------------------- */
    snprintf(log_msg, sizeof(log_msg),
             "[Thread %lu] Waiting for version from client %s",
             (unsigned long)my_tid, client_ip);
    log_event(log_msg);

    /* Receive username */

    if(receive_message(client_sock,
                   username,
                   sizeof(username)) <= 0)
    {
        client_disconnect_cleanup(client_sock);
        pthread_exit(NULL);
    }

    /* Receive password */

    if(receive_message(client_sock,
                   password,
                   sizeof(password)) <= 0)
    {
        client_disconnect_cleanup(client_sock);
        pthread_exit(NULL);
    }

    if(strcmp(username, auth_username) != 0 || strcmp(password, auth_password) != 0)
    {
        log_event("[AUTH] Authentication failed");

        send_message(client_sock,
                 MSG_AUTH_FAILED);

        client_disconnect_cleanup(client_sock);

        pthread_exit(NULL);
    }
    send_message(client_sock, MSG_AUTH_OK);

    log_event("[AUTH] Authentication successful");

    if (receive_message(client_sock, version_buf, sizeof(version_buf)) <= 0 ) 
    {
        /* Client disconnected or error before sending version */
        snprintf(log_msg, sizeof(log_msg),
                 "[Thread %lu] ERROR: failed to receive version from %s",
                 (unsigned long)my_tid, client_ip);
        log_event(log_msg);

        client_disconnect_cleanup(client_sock);  // Clean up resources and update display for client disconnect

        pthread_exit(NULL);   /* Exit this thread cleanly */    
    }

    char *endptr;  // For strtol to check if the entire string was a valid number

    client_version = strtol(version_buf, &endptr, 10);

    if (*endptr != '\0')
    {
        log_event("Invalid version received");

        client_disconnect_cleanup(client_sock);

        pthread_exit(NULL);
    }

    snprintf(log_msg, sizeof(log_msg),
             "[Thread %lu] Client %s sent version: %d",
             (unsigned long)my_tid, client_ip, client_version);  // Log the received version number for this client
    log_event(log_msg);  // Log the received version number for this client

    /* -------------------------------------------------------
     * Step 2: Lock the mutex and read the latest version.
     *   pthread_mutex_lock(&count_mutex);
     *   ... read shared data ...
     *   pthread_mutex_unlock(&count_mutex);
     * ------------------------------------------------------- */
    pthread_mutex_lock(&active_clients_mutex);
    server_version = latest_version;  /* Read the shared latest_version while holding the mutex */
    pthread_mutex_unlock(&active_clients_mutex);

    snprintf(log_msg, sizeof(log_msg),
             "[Thread %lu] Server latest version: %d | Client version: %d",
             (unsigned long)my_tid, server_version, client_version);
    log_event(log_msg);

    /* -------------------------------------------------------
     * Step 3: Compare versions and respond to the client.
     * ------------------------------------------------------- */
    if ( client_version < server_version ) {
        /* --- Client is outdated: tell them an update is available --- */
        snprintf(log_msg, sizeof(log_msg),
                 "[Thread %lu] Client %s is OUTDATED (v%d < v%d). Sending update.",
                 (unsigned long)my_tid, client_ip, client_version, server_version);
        log_event(log_msg);

        /* Send the "UPDATE_AVAILABLE" message */
        if ( send_message(client_sock, MSG_UPDATE_AVAILABLE) < 0 ) {
            snprintf(log_msg, sizeof(log_msg),
                     "[Thread %lu] ERROR: failed to send UPDATE_AVAILABLE to %s",
                     (unsigned long)my_tid, client_ip);
            log_event(log_msg);
            
            client_disconnect_cleanup(client_sock);  // Clean up resources and update display for client disconnect

            pthread_exit(NULL);   /* Exit this thread cleanly */   
        }

        /* Step 4: Send the update file */
        snprintf(log_msg, sizeof(log_msg),
                 "[Thread %lu] Sending update file to %s",
                 (unsigned long)my_tid, client_ip);
        log_event(log_msg);

        if ( send_file(client_sock, update_file_path) < 0 ) {
            /* File transfer failed */
            snprintf(log_msg, sizeof(log_msg),
                     "[Thread %lu] ERROR: file transfer FAILED for client %s",
                     (unsigned long)my_tid, client_ip);
            log_event(log_msg);
        }
        else {
            /* File transfer succeeded */
            snprintf(log_msg, sizeof(log_msg),
                     "[Thread %lu] File transfer COMPLETED for client %s",
                     (unsigned long)my_tid, client_ip);
            log_event(log_msg);
        }
    }
    else {
        /* --- Client is already up to date --- */
        snprintf(log_msg, sizeof(log_msg),
                 "[Thread %lu] Client %s is UP TO DATE (v%d).",
                 (unsigned long)my_tid, client_ip, client_version);
        log_event(log_msg);

        /* Send the "UP_TO_DATE" message */
        if ( send_message(client_sock, MSG_UP_TO_DATE) < 0 ) {
            snprintf(log_msg, sizeof(log_msg),
                     "[Thread %lu] ERROR: failed to send UP_TO_DATE to %s",
                     (unsigned long)my_tid, client_ip);
            log_event(log_msg);
        }
    }

    /* -------------------------------------------------------
     * Step 5: Close this client's socket and exit the thread.
     * pthread_exit() ends the thread cleanly.
     * Since we called pthread_detach() in server.c, no join needed.
     * ------------------------------------------------------- */
    snprintf(log_msg, sizeof(log_msg),
             "[Thread %lu] Disconnecting client %s. Thread exiting.",
             (unsigned long)my_tid, client_ip);
    log_event(log_msg);

    client_disconnect_cleanup(client_sock);  // Clean up resources and update display for client disconnect

    pthread_exit(NULL);   /* Exit this thread cleanly */   

    return NULL;  /* Never reached, but keeps compiler happy */
}