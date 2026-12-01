/* ============================================================
 * File: utils.c
 * Description: Config file reader.
 *
 * Config file format : KEY=VALUE, one per line, # is a comment
 *
 * Parsing approach: read line by line, split at '=', match key names.
 * where values come from argv[] or files, not compiled-in constants.
 * ============================================================ */

#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Maximum length of one line in the config file */
#define MAX_LINE 512

/* ------------------------------------------------------------------
 * Helper: strip_newline()
 * Removes the trailing '\n' or '\r\n' from a string in place.
 * ------------------------------------------------------------------ */
static void strip_newline(char *str)
{
    int len = strlen(str);  // Get the length of the string
    /* Walk backwards and null-terminate at the first non-whitespace from end */
    while ( len > 0 && (str[len-1] == '\n' || str[len-1] == '\r' || str[len-1] == ' '  || str[len-1] == '\t') ) 
    {
        str[--len] = '\0';  // Replace the trailing newline or whitespace with a null terminator
    }
}

/* ------------------------------------------------------------------
 * read_server_config()
 * ------------------------------------------------------------------ */
int read_server_config(const char *file_path, ServerConfig *cfg)
{
    FILE *fp;           /* File handle */
    char  line[MAX_LINE]; /* One line from the file */
    char *key;          /* Pointer to the part before '=' */
    char *value;        /* Pointer to the part after  '=' */

    /* Try to open the config file */
    fp = fopen(file_path, "r");
    if ( fp == NULL ) {
        perror("read_server_config(): fopen() failed");
        fprintf(stderr, "  -> Tried to open: %s\n", file_path);
        return -1;
    }

    /* Set safe default values in case a key is missing in the file */
    cfg->port           = 8080;
    cfg->latest_version = 1;
    strcpy(cfg->update_file_path, "data/update_package.bin");
    strcpy(cfg->log_file_path, "logs/server_log.txt");

    /* Read the file line by line */
    while ( fgets(line, sizeof(line), fp) != NULL ) {

        strip_newline(line);  /* Remove trailing newline */

        /* Skip empty lines and comment lines starting with '#' */
        if ( line[0] == '\0' || line[0] == '#' )
            continue;

        /* Split the line at the '=' character */
        key = strtok(line, "=");    /* Everything before '=' */
        value = strtok(NULL, "");   /* Everything after  '=' */

        /* If either part is missing, skip this line */
        if ( key == NULL || value == NULL )
            continue;

        /* Trim whitespace from key and value */
        while ( *key   == ' ' ) key++;    /* Skip leading spaces in key */
        while ( *value == ' ' ) value++;  /* Skip leading spaces in value */

        /* Match the key and store the value in the struct */
        if ( strcmp(key, "PORT") == 0 ) {
            cfg->port = atoi(value);  /* atoi: convert text "8080" to int 8080 */
        }
        else if ( strcmp(key, "LATEST_VERSION") == 0 )   // Latest version number
        {
            cfg->latest_version = atoi(value);  // Convert the version number from text to int and store it in the struct
        }
        else if ( strcmp(key, "UPDATE_FILE") == 0 ) // Update file path
        {
            strncpy(cfg->update_file_path, value, sizeof(cfg->update_file_path) - 1);  // Copy the update file path string into the struct, ensuring we don't overflow the buffer
            cfg->update_file_path[sizeof(cfg->update_file_path) - 1] = '\0';  // Ensure null-termination of the update file path string in case it was too long
        }
        else if ( strcmp(key, "LOG_FILE") == 0 )  // Log file path
        {
            strncpy(cfg->log_file_path, value, sizeof(cfg->log_file_path) - 1);  // Copy the log file path string into the struct, ensuring we don't overflow the buffer
            cfg->log_file_path[sizeof(cfg->log_file_path) - 1] = '\0';  // Ensure null-termination of the log file path string in case it was too long
        }
        else if(strcmp(key, "USERNAME") == 0)
        {
            strncpy(cfg->username, value, sizeof(cfg->username)-1);

            cfg->username[sizeof(cfg->username)-1] = '\0';
        }
        else if(strcmp(key, "PASSWORD") == 0)
        {
            strncpy(cfg->password, value, sizeof(cfg->password)-1);

            cfg->password[sizeof(cfg->password)-1] = '\0';
        }
        /* Unknown keys are silently ignored */
    }

    fclose(fp);  // Close the file when done
    return 0;  /* Success */
}

/* ------------------------------------------------------------------
 * read_client_config()
 * ------------------------------------------------------------------ */
int read_client_config(const char *file_path, ClientConfig *cfg)
{
    FILE *fp;
    char  line[MAX_LINE];
    char *key;
    char *value;

    fp = fopen(file_path, "r");  // Try to open the config file for reading
    if ( fp == NULL )   // If fopen failed, print an error message and return -1 to indicate failure
    {
        perror("read_client_config(): fopen() failed");
        fprintf(stderr, "  -> Tried to open: %s\n", file_path);
        return -1;
    }

    /* Set safe defaults */
    strcpy(cfg->server_ip,      "127.0.0.1");
    cfg->port            = 8080;
    cfg->current_version = 1;
    strcpy(cfg->save_dir, "data/");
    strcpy(cfg->log_file_path, "logs/client_log.txt");

    /*
    These are fallback default values, not operational configuration values. 
    The actual runtime values come from the configuration file. 
    The defaults exist only to ensure the application remains functional if a configuration entry is missing or malformed, improving reliability and fault tolerance.
    */

    /* Same parse loop as server config */
    while ( fgets(line, sizeof(line), fp) != NULL ) 
    {
        strip_newline(line);  // Remove trailing newline characters from the line we just read, so we can parse it cleanly

        if ( line[0] == '\0' || line[0] == '#' )  // Skip empty lines and comment lines starting with '#'
            continue;

        key   = strtok(line, "=");  // Split the line at the '=' character. key points to the part before '=', and value points to the part after '='.
        value = strtok(NULL, "");  // strtok(NULL, "") continues parsing the same line and gives us the next token, which is the value after '='. If there is no '=', value will be NULL.

        if ( key == NULL || value == NULL )  // If either key or value is missing (e.g. line doesn't contain '=', or is malformed), skip this line and continue to the next one
            continue;

        while ( *key   == ' ' ) key++;  // Skip leading spaces in the key string to allow for formatting flexibility in the config file
        while ( *value == ' ' ) value++;  // Skip leading spaces in the value string for the same reason, so that "PORT= 8080" is treated the same as "PORT=8080"

        if ( strcmp(key, "SERVER_IP") == 0 )   // If the key is "SERVER_IP", copy the value into the server_ip field of the config struct, ensuring we don't overflow the buffer and that it's null-terminated
        {
            strncpy(cfg->server_ip, value, sizeof(cfg->server_ip) - 1);  // Copy the server IP string into the struct, ensuring we don't overflow the buffer
            cfg->server_ip[sizeof(cfg->server_ip) - 1] = '\0';  // Ensure null-termination of the server_ip string in case the value was too long for the buffer
        }
        else if ( strcmp(key, "PORT") == 0 )   // If the key is "PORT", convert the value from text to an integer and store it in the port field of the config struct
        {
            cfg->port = atoi(value);  // Convert the port number from text to int and store it in the struct
        }
        else if ( strcmp(key, "CURRENT_VERSION") == 0 )   // If the key is "CURRENT_VERSION", convert the value from text to an integer and store it in the current_version field of the config struct
        {
            cfg->current_version = atoi(value);  // Convert the current version number from text to int and store it in the struct
        }
        else if ( strcmp(key, "SAVE_DIR") == 0 )   // If the key is "SAVE_DIR", copy the value into the save_dir field of the config struct, ensuring we don't overflow the buffer and that it's null-terminated
        {
            strncpy(cfg->save_dir, value, sizeof(cfg->save_dir) - 1);  // Copy the save directory string into the struct, ensuring we don't overflow the buffer
            cfg->save_dir[sizeof(cfg->save_dir) - 1] = '\0';  // Ensure null-termination of the save_dir string in case the value was too long for the buffer
        }
        else if ( strcmp(key, "LOG_FILE") == 0 )   // If the key is "LOG_FILE", copy the value into the log_file_path field of the config struct, ensuring we don't overflow the buffer and that it's null-terminated
        {
            strncpy(cfg->log_file_path, value, sizeof(cfg->log_file_path) - 1);  // Copy the log file path string into the struct, ensuring we don't overflow the buffer
            cfg->log_file_path[sizeof(cfg->log_file_path) - 1] = '\0';  // Ensure null-termination of the log_file_path string in case the value was too long for the buffer
        }
        else if(strcmp(key, "USERNAME") == 0)
        {
            strncpy(cfg->username, value, sizeof(cfg->username)-1);

            cfg->username[sizeof(cfg->username)-1] = '\0';
        }
        else if(strcmp(key, "PASSWORD") == 0)
        {
            strncpy(cfg->password, value, sizeof(cfg->password)-1);

            cfg->password[sizeof(cfg->password)-1] = '\0';
        }
    }

    fclose(fp);  // Close the file when done
    return 0;
}

/* ------------------------------------------------------------------
 * getCurrentVersion()
 *
 * Returns the current_version field.
 * Named as the project spec requires: int getCurrentVersion()
 * ------------------------------------------------------------------ */
int getCurrentVersion(const ClientConfig *cfg)
{
    return cfg->current_version;  // Return the current version number
}