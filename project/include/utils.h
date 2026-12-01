/* ============================================================
 * File: utils.h
 * Description: Header for utility functions.
 *
 * avoid hard-coding values. Instead, read them from a config file passed as a command-line argument.
 * Pattern:
 *   if (argc != 4) { printf("Please provide..."); exit(-1); }
 *   n = atoi(argv[1]);
 *   config_file = argv[2];
 * ============================================================ */

#ifndef UTILS_H
#define UTILS_H

#include <stdio.h>

/* ------------------------------------------------------------------
 * ServerConfig
 * Holds all settings read from the server config file.
 * ------------------------------------------------------------------ */
typedef struct 
{
    int  port;                     /* Port number to listen on, e.g. 8080 */
    int  latest_version;           /* The newest software version number, e.g. 5 */
    char update_file_path[256];    /* Path to the update package file */
    char log_file_path[256];       /* Path to write logs to */
    char username[64];             
    char password[64];
} ServerConfig;

/* ------------------------------------------------------------------
 * ClientConfig
 * Holds all settings read from the client config file.
 * ------------------------------------------------------------------ */
typedef struct 
{
    char server_ip[128];           /* Server hostname or IP, e.g. "127.0.0.1" */
    int  port;                     /* Server port to connect to */
    int  current_version;          /* This client's current software version */
    char save_dir[256];            /* Where to save the downloaded update file */
    char log_file_path[256];       /* Path to write client-side logs to */
    char username[64];
    char password[64];
} ClientConfig;

/* ------------------------------------------------------------------
 * read_server_config()
 *
 * Reads the server config file (format: KEY=VALUE, one per line).
 * Fills the ServerConfig struct.
 * Returns 0 on success, -1 on failure.
 * ------------------------------------------------------------------ */
int read_server_config(const char *file_path, ServerConfig *cfg);

/* ------------------------------------------------------------------
 * read_client_config()
 *
 * Reads the client config file.
 * Fills the ClientConfig struct.
 * Returns 0 on success, -1 on failure.
 * ------------------------------------------------------------------ */
int read_client_config(const char *file_path, ClientConfig *cfg);

/* ------------------------------------------------------------------
 * getCurrentVersion()
 *
 * Returns the current version number from a ClientConfig.
 * Named as the project specifies: int getCurrentVersion()
 * ------------------------------------------------------------------ */
int getCurrentVersion(const ClientConfig *cfg);

#endif /* UTILS_H */