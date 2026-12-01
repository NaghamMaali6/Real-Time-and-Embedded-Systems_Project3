/* ============================================================
 * File: client.c
 * Description: The Client Application.
 *
 * How to run:
 *   ./client config/client_config.txt
 *
 * Main flow (matching project spec):
 *   1. Read config file (server IP, port, current version)
 *   2. Call CheckForUpdate() which does everything below
 *   3. Connect to server
 *   4. Send current version (from getCurrentVersion())
 *   5. Wait for server response
 *   6. If UPDATE_AVAILABLE: download file and save it
 *   7. If UP_TO_DATE: display message and close
 *
 * pattern:
 *   - argc/argv for config (no hard-coding)
 *   - exit(-1), exit(1), exit(2) with codes
 *   - Checking all return values for errors and logging them
 *   - socket/connect pattern for client setup
 * ============================================================ */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>  // For memset(), strncpy(), etc.
#include <unistd.h>
#include <signal.h>       /* For signal handling (SIGINT = Ctrl+C) */
#include <time.h>    // For seeding the random number generator
#include <sys/types.h>  // For data types used in socket programming

#include "utils.h"      /* read_client_config(), getCurrentVersion() */
#include "network.h"    /* connect_to_server(), send_message(), receive_message() */
#include "logs.h"       /* init_log(), log_event(), close_log() */

#define MAX_RETRIES 3  //Try to connect if faild at most 3 times
#define RETRY_DELAY 2  //Wait 2 seconds between attempts

/* ------------------------------------------------------------------
 * Global socket fd so the signal handler can close it.
 * Set to -1 when no connection is open.
 * ------------------------------------------------------------------ */
static int g_sockfd = -1;

/* ------------------------------------------------------------------
 * client_signal_handler()
 *
 * Called on Ctrl+C (SIGINT) or SIGTERM.
 * Closes any open socket, flushes the log, and exits cleanly.
 * ------------------------------------------------------------------ */
static void client_signal_handler(int sig)
{
    printf("\n[Client] Signal %d received. Shutting down...\n", sig);
    log_event("[Client] Shutdown signal received. Closing.");

    if ( g_sockfd >= 0 )  // If the global socket file descriptor is valid (i.e., we have an open connection), close it to free resources
    {
        close(g_sockfd);  // Close the socket to free resources and signal to the server that we're disconnecting
        g_sockfd = -1;  // Reset the global socket file descriptor to -1 to indicate that we no longer have an open connection
    }

    close_log();  // Flush and close the log file to ensure all logs are saved before exiting
    exit(0);
}

/* ------------------------------------------------------------------
 * CheckForUpdate()
 *
 * The main function the project spec requires.
 * Performs: connect -> send version -> receive response -> act.
 *
 * Parameters:
 *   cfg - the loaded client configuration
 *
 * Returns: 0 on success (update done or already up to date)
 *         -1 on error
 * ------------------------------------------------------------------ */
int CheckForUpdate(const ClientConfig *cfg)
{
    int  sockfd;                /* The socket connected to the server */
    int  current_ver;           /* Our current version number */
    char version_str[VERSION_SIZE]; /* Version as text to send */
    char response[BUFFER_SIZE]; /* Server's response message */
    char save_path[512];        /* Where to save the downloaded file */
    char log_msg[256];          /* Buffer for log messages */
    char auth_response[64];

    int  attempt;

    /* -------------------------------------------------------
     * Log the start of an update check.
     * ------------------------------------------------------- */
    log_event("[Client] ===== CheckForUpdate() Starting =====");

    /* -------------------------------------------------------
     * Get our current version using the function the spec requires.
     * int getCurrentVersion() - defined in utils.c
     * ------------------------------------------------------- */
    current_ver = getCurrentVersion(cfg);  // Get the current version number from the config struct using the getCurrentVersion() function defined in utils.c

    snprintf(log_msg, sizeof(log_msg),
             "[Client] Current version: %d | Server: %s:%d",
             current_ver, cfg->server_ip, cfg->port);
    log_event(log_msg);

    printf("[Client] Checking for updates...\n");
    printf("[Client] My current version: %d\n", current_ver);
    printf("[Client] Connecting to server %s:%d ...\n", cfg->server_ip, cfg->port);

    /* ----------------------------------------------------------------------------------------
     * Step 1: Establish connection with the update server
     * Automatic retries : Client attempts reconnection several times before reporting failure
     * ----------------------------------------------------------------------------------------- */
    sockfd = -1;

    for (attempt = 1; attempt <= MAX_RETRIES; attempt++)
    {
        printf("[Client] Connection attempt %d/%d...\n",
           attempt,
           MAX_RETRIES);

        log_event("[Client] Attempting to connect to server...");

        sockfd = connect_to_server(
                cfg->server_ip,
                cfg->port);

        if (sockfd >= 0)
        {
            printf("[Client] Connected successfully.\n");
            break;
        }

        printf("[Client] Connection failed.\n");

        if (attempt < MAX_RETRIES)
        {
            printf("[Client] Retrying in %d seconds...\n", RETRY_DELAY);

            sleep(RETRY_DELAY);
        }
    }

    if (sockfd < 0)
    {
        log_event("[Client] ERROR: All connection attempts failed.");

        fprintf(stderr, "[Client] ERROR: Could not connect after %d attempts.\n", MAX_RETRIES);

        return -1;
    }

    /* Register the open socket globally so signal handler can close it */
    g_sockfd = sockfd;

    log_event("[Client] Connected to server successfully.");
    printf("[Client] Connected to server.\n");
    if(send_message(sockfd, cfg->username) < 0)
    {
        close(sockfd);
        g_sockfd = -1;
        return -1;
    }

    if(send_message(sockfd, cfg->password) < 0)
    {
        close(sockfd);
        g_sockfd = -1;
        return -1;
    }
    if(receive_message(sockfd,
                   auth_response,
                   sizeof(auth_response)) <= 0)
    {
        close(sockfd);
        g_sockfd = -1;
        return -1;
    }

    if (strcmp(auth_response, MSG_AUTH_OK) == 0)
    {
        printf("[Client] Authentication successful.\n");
    }
    else
    {
        printf("[Client] Invalid authentication response.\n");
        close(sockfd);
        g_sockfd = -1;
        return -1;
    }
    int delay = 3 + (rand() % 6);  // Random delay between 3 and 8 seconds so clients won't all connect/disconnect at the same time
    sleep(delay);  // Simulate some delay before sending the version, to make the logs more interesting and less synchronized if multiple clients are run at the same time

    /* -------------------------------------------------------
     * Step 2: Send the current software version to the server.
     * Convert the int to a string and send it.
     * ------------------------------------------------------- */
    snprintf(version_str, sizeof(version_str), "%d", current_ver);

    snprintf(log_msg, sizeof(log_msg), "[Client] Sending version number: %s", version_str); // Log the version number we're sending to the server
    log_event(log_msg);  // Log the version number we're sending to the server

    if ( send_message(sockfd, version_str) < 0 )  // If send_message returns -1, it means there was an error sending the version string to the server
    {
        log_event("[Client] ERROR: Failed to send version to server.");
        close(sockfd);
        g_sockfd = -1;
        return -1;
    }

    printf("[Client] Version sent. Waiting for server response...\n");

    /* -------------------------------------------------------
     * Step 3: Wait for the server's response message.
     * The server will send either:
     *   "UPDATE_AVAILABLE"  -> we need to download
     *   "UP_TO_DATE"        -> we are current
     * ------------------------------------------------------- */
    if ( receive_message(sockfd, response, sizeof(response)) <= 0 ) // If receive_message returns 0 or negative, it means the connection was closed or an error occurred while trying to read the server's response
    {
        log_event("[Client] ERROR: Failed to receive response from server.");
        close(sockfd);  // Close the socket since we're done with it
        g_sockfd = -1;
        return -1;
    }

    log_event("[Client] Server response received.");  // Log that we got a response from the server

    /* -------------------------------------------------------
     * Step 4: Act based on the server's response.
     * ------------------------------------------------------- */
    if ( strcmp(response, MSG_UPDATE_AVAILABLE) == 0 )  // If the server responded with "UPDATE_AVAILABLE", it means our current version is outdated and we need to download the update file
    {
        /* ---- Update is available ---- */
        printf("\n[Client] *** UPDATE AVAILABLE! Downloading... ***\n");
        log_event("[Client] Update available. Starting file download...");

        /* Build the full save path: save_dir + "update_package.bin" */
        snprintf(save_path, sizeof(save_path),
                 "%supdate_package.bin", cfg->save_dir);

        /* Step 5: Download the update file from the server */
        if ( receive_file(sockfd, save_path) < 0 ) {
            log_event("[Client] ERROR: File download FAILED.");
            fprintf(stderr, "[Client] ERROR: Failed to download update file.\n");
            close(sockfd);
            g_sockfd = -1;
            return -1;
        }

        log_event("[Client] Update file downloaded.");
        printf("[Client] Download complete! File saved to: %s\n", save_path);

        /* Step 6: Simulate installing the update.
         * The project says "simulation is sufficient". */
        log_event("[Client] Simulating installation of update...");
        printf("[Client] Simulating installation...\n");
        sleep(1);  /* Simulate some processing time */
        printf("[Client] *** Update installed successfully! ***\n");
        log_event("[Client] Installation simulation complete.");

    }
    else if ( strcmp(response, MSG_UP_TO_DATE) == 0 )  // If the server responded with "UP_TO_DATE", it means our current version is already the latest, and no update is needed
    {
        /* ---- Already up to date ---- */
        printf("\n[Client] *** You are already up to date! No update needed. ***\n");
        log_event("[Client] Server confirmed: already up to date. No action needed.");
    }
    else 
    {
        /* ---- Unknown response ---- */
        log_event("[Client] WARNING: Unknown server response received.");
        fprintf(stderr, "[Client] WARNING: Unexpected response from server.\n");
    }

    /* -------------------------------------------------------
     * Step 7: Close the connection gracefully.
     * ------------------------------------------------------- */
    close(sockfd);
    g_sockfd = -1;  // Clear the global socket fd since it's now closed
    log_event("[Client] Connection closed.");
    printf("[Client] Connection closed.\n");
    log_event("[Client] ===== CheckForUpdate() Done =====");

    return 0;
}

/* ------------------------------------------------------------------
 * main()
 *
 * Entry point.
 * Expects exactly 1 argument: the config file path.
 * ------------------------------------------------------------------ */
int main(int argc, char *argv[])
{
    srand(time(NULL) ^ getpid());  // Seed the random number generator with a combination of the current time and process ID to ensure different random sequences across runs

    ClientConfig cfg;   /* Config loaded from file */
    int result;         /* Return value from CheckForUpdate */

    /* -------------------------------------------------------
     * Validate command-line arguments.
     * if (argc != 2) { ... exit(-1); }
     * ------------------------------------------------------- */
    if ( argc != 2 ) 
    {
        fprintf(stderr, "Usage: %s <client_config_file>\n", argv[0]);
        fprintf(stderr, "  Example: %s ../config/client_config.txt\n", argv[0]);
        exit(-1);  /* -1 = wrong usage */
    }

    /* -------------------------------------------------------
     * Read the config file.
     * argv[1] is the path to client_config.txt
     * ------------------------------------------------------- */
    if ( read_client_config(argv[1], &cfg) < 0 ) 
    {
        fprintf(stderr, "[Client] ERROR: Failed to read config file: %s\n", argv[1]);
        exit(1);  /* 1 = config error */
    }

    printf("[Client] Config loaded from: %s\n", argv[1]);
    printf("[Client] Server IP     : %s\n", cfg.server_ip);
    printf("[Client] Server Port   : %d\n", cfg.port);
    printf("[Client] My Version    : %d\n", cfg.current_version);

    /* -------------------------------------------------------
     * Initialize the log file.
     * ------------------------------------------------------- */
    if ( init_log(cfg.log_file_path) < 0 ) 
    {
        fprintf(stderr, "[Client] WARNING: Could not open log file. Logging to stdout only.\n");
    }

    log_event("[Client] ===== Client Application Starting =====");

    signal(SIGINT, client_signal_handler); // Handle Ctrl+C for graceful shutdown
    signal(SIGTERM, client_signal_handler);  // Handle kill command for graceful shutdown

    /* -------------------------------------------------------
     * Call CheckForUpdate() - the main function the spec requires.
     * This does everything: connect, send version, download if needed.
     * ------------------------------------------------------- */
    result = CheckForUpdate(&cfg);

    if ( result < 0 )  // If CheckForUpdate returned -1, it means an error occurred during the update check process
    {
        log_event("[Client] CheckForUpdate() encountered an error.");
        fprintf(stderr, "[Client] Update check failed. See log for details.\n");
        close_log();
        exit(2);  /* 2 = runtime error */
    }

    close_log();  // Clean up log file resources before exiting
    return 0;
}