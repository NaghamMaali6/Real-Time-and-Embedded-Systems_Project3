/* ============================================================
 * File: server.c
 * Description: The Update Server.
 *
 * How to run:
 *   ./server config/server_config.txt
 *
 * Main flow:
 *   1. Read config file (port, version, update file path)
 *   2. Initialize logging
 *   3. Initialize OpenGL display window
 *   4. Create listening socket (setup_server_socket)
 *   5. Loop: accept() a new client
 *       -> malloc a ClientThreadArgs struct
 *       -> pthread_create() a new thread for that client
 *       -> pthread_detach() so the thread cleans itself up
 *   6. Each thread runs handle_client() from threads.c
 *
 *
 * - argc/argv for config file (The config file path is passed as a command-line argument so no hard-coding)
 * - exit(-1), exit(1), exit(2) with meaningful codes
 * - socket/bind/listen/accept pattern for server setup
 * - pthread_create + pthread_detach for client threads
 * - Mutex to protect shared state (latest_version, log file, active client count)
 * - inet_ntoa() to get client IP string for logging
 * ============================================================ */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>         // For memset(), strncpy(), etc.
#include <unistd.h>
#include <signal.h>         /* For signal handling (SIGINT = Ctrl+C) */
#include <sys/types.h>      // For data types used in socket programming
#include <sys/socket.h>     // For socket(), bind(), listen(), accept()
#include <netinet/in.h>     // For struct sockaddr_in, htons(), htonl(), INADDR_ANY
#include <arpa/inet.h>      /* inet_ntoa() - converts IP to string */
#include <pthread.h>       /* For pthreads: pthread_t, pthread_create(), pthread_mutex_t, etc. */

#include "utils.h"          /* read_server_config(), ServerConfig */
#include "network.h"        /* setup_server_socket(), BUFFER_SIZE */
#include "threads.h"        /* handle_client(), ClientThreadArgs */
#include "logs.h"           /* init_log(), log_event(), close_log() */
#include "graphics.h"       /* init_graphics(), start_graphics_loop() */
#include <errno.h>         /* For errno and EINTR */

/* ------------------------------------------------------------------
 * Global variables shared between main and the client threads.
 * ------------------------------------------------------------------ */
int latest_version = 1;              /* Read from config; shared with threads */
char update_file_path[256] = "";      /* Path to update file; shared with threads */

/* A global count of currently active client threads (for the display) */
int active_clients = 0;
int total_connections = 0;
pthread_mutex_t active_clients_mutex = PTHREAD_MUTEX_INITIALIZER;

/* The main listening socket (global so the signal handler can close it) */
static int listening_sock = -1;

/* Store argc/argv globally so server thread can access config path */
static int g_argc;
static char **g_argv;

char auth_username[64] = "";
char auth_password[64] = "";

/* ------------------------------------------------------------------
 * signal_handler()
 *
 * Called when the user presses Ctrl+C (SIGINT) or when the
 * program receives SIGTERM. We clean up and exit gracefully.
 * ------------------------------------------------------------------ */
static void signal_handler(int sig)
{
    printf("\n[Server] Signal %d received. Shutting down...\n", sig);

    /* Log the shutdown event */
    log_event("[Server] Shutdown signal received. Server stopping.");

    /* Close the listening socket so accept() unblocks */
    if ( listening_sock >= 0 ) {
        close(listening_sock);
        listening_sock = -1;  // Set to -1 to indicate it's closed
    }

    close_log();   /* Flush and close the log file */
    exit(0);       /* Clean exit */
}

static void *server_thread(void *arg)  // The main server thread function, which sets up the server and handles incoming client connections
{
    (void)arg;

    ServerConfig        cfg;  // Config read from file
    struct sockaddr_in  client_addr;  // For storing client address info from accept()
    socklen_t           client_len;  // Length of client_addr, needed for accept()
    int                 client_sock;  // Socket descriptor for the accepted client connection
    pthread_t           tid;
    ClientThreadArgs   *args;
    char                log_msg[256];  // Buffer for constructing log messages
    char                client_ip[64];  // Buffer to hold the client's IP address as a string

    /* ---------------- */
    /* Read config */
    /* ---------------- */
    if ( read_server_config(g_argv[1], &cfg) < 0 )  // If read_server_config returns -1, it means there was an error reading the config file, so we log the error and exit with code 1 to indicate a config error
    {
        fprintf(stderr, "[Server] ERROR: Failed to read config file: %s\n", g_argv[1]);
        exit(1);
    }

    latest_version = cfg.latest_version;  // Set the global latest_version variable from the config so client threads can access it
    
    strncpy(auth_username, cfg.username, sizeof(auth_username)-1);
    auth_username[sizeof(auth_username)-1] = '\0';

    strncpy(auth_password, cfg.password, sizeof(auth_password)-1);
    auth_password[sizeof(auth_password)-1] = '\0';

    update_display_status(0, latest_version, "Server starting...");  // Update the display with 0 clients, the latest version from config, and a starting message

    snprintf(update_file_path,
             sizeof(update_file_path),
             "%s",
             cfg.update_file_path);

    printf("[Server] Config loaded from: %s\n", g_argv[1]);
    printf("[Server] Port          : %d\n", cfg.port);
    printf("[Server] Latest version: %d\n", cfg.latest_version);
    printf("[Server] Update file   : %s\n", cfg.update_file_path);
    printf("[Server] Log file      : %s\n", cfg.log_file_path);

    /* ------------------------------------------------------- */
    /* Logging */
    /* ------------------------------------------------------- */
    if ( init_log(cfg.log_file_path) < 0 ) {
        fprintf(stderr,
                "[Server] WARNING: Could not open log file.\n");
    }

    log_event("[Server] ===== Server Starting Up =====");

    /* ------------------------------------------------------- */
    /* Signals */
    /* ------------------------------------------------------- */
    signal(SIGINT,  signal_handler);  // Handle Ctrl+C for graceful shutdown
    signal(SIGTERM, signal_handler);  // Handle kill command for graceful shutdown
    signal(SIGPIPE, SIG_IGN);  // Ignore SIGPIPE to prevent crashing when trying to send to a disconnected client

    /* ------------------------------------------------------- */
    /* Create listening socket */
    /* ------------------------------------------------------- */
    listening_sock = setup_server_socket(cfg.port);

    if ( listening_sock < 0 ) {
        log_event("[Server] FATAL: Failed to create listening socket.");
        exit(2);
    }

    snprintf(log_msg,
             sizeof(log_msg),
             "[Server] Listening on port %d",
             cfg.port);

    log_event(log_msg);

    printf("[Server] Running on port %d...\n", cfg.port);

    /* --------------- */
    /* Accept loop */
    /* --------------- */
    while (1)
    {
        client_len = sizeof(client_addr);  // Must initialize this before accept()

        client_sock = accept(listening_sock, (struct sockaddr *)&client_addr, &client_len);  // accept() will block here until a new client connects

        if ( client_sock < 0 )  
        {
            if ( errno == EINTR )  // accept() was interrupted by a signal (like our signal_handler), so we should check if we should exit or just continue accepting
                continue;

            perror("[Server] accept() failed");
            continue;
        }

        strncpy(client_ip, inet_ntoa(client_addr.sin_addr), sizeof(client_ip) - 1);  // Convert the client's IP address to a string and store it in client_ip

        client_ip[sizeof(client_ip) - 1] = '\0';  // Ensure null-termination

        snprintf(log_msg, sizeof(log_msg), "[Server] New connection from: %s", client_ip);  // Log the new client connection with their IP address

        log_event(log_msg);  // Log the new client connection with their IP address

        pthread_mutex_lock(&active_clients_mutex);  // Lock the mutex before modifying shared state

        active_clients++;  // Increment the count of active clients for display purposes

        total_connections++;  // Increment the total connections count for display purposes
        
        update_total_connections();  // Update the display with the new total connections count

        trigger_network_pulse();  // Trigger a visual pulse on the display to indicate recent network activity

        pthread_mutex_unlock(&active_clients_mutex);  // Unlock the mutex after modifying shared state

        update_display_status(active_clients, latest_version, log_msg);  // Update the display with the new client count and latest event message

        args = (ClientThreadArgs *)malloc(sizeof(ClientThreadArgs));  // Allocate a new argument struct for this client thread

        if ( args == NULL ) 
        {
            perror("[Server] malloc failed");

            close(client_sock);

            continue;
        }

        args->client_sock = client_sock;  // Store the client's socket descriptor in the argument struct for the thread to use

        snprintf(args->client_ip, sizeof(args->client_ip), "%s", client_ip);  // Store the client's IP address string in the argument struct for the thread to use

        if ( pthread_create(&tid, NULL, handle_client, (void *)args) != 0 )  // Create a new thread to handle this client, passing the argument struct we just filled out
        {
            perror("[Server] pthread_create failed");

            free(args);  // Free the argument struct since the thread won't be able to use it

            close(client_sock);  // Close the client's socket since we won't be able to handle them

            continue;
        }

        pthread_detach(tid);  // Detach the thread so it will clean up its own resources when it finishes, and we don't have to call pthread_join() on it
    }

    return NULL;
}

/* ------------------------------------------------------------------
 * main()
 *
 * Entry point. Expects exactly 1 argument: the config file path.
 * ------------------------------------------------------------------ */
int main(int argc, char *argv[])
{
    pthread_t server_tid;  // Thread ID for the server thread that will run the accept loop

    /* Validate arguments */
    if ( argc != 2 ) {

        fprintf(stderr,
                "Usage: %s <server_config_file>\n",
                argv[0]);

        exit(-1);
    }

    /* Save globally */
    g_argc = argc;
    g_argv = argv;

    /* Initialize graphics */
    init_graphics(&argc, argv);

    /* Start server thread */
    pthread_create(
        &server_tid,
        NULL,
        server_thread,
        NULL
    );

    /* GLUT runs in MAIN thread */
    start_graphics_loop();

    return 0;
}