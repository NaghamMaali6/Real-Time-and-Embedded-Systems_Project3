/* ============================================================
 * File: network.h
 * Description: Header file for all socket/network functions.
 * ============================================================ */

#ifndef NETWORK_H        /* Guard: prevents this file from being included twice */
#define NETWORK_H

/* ---- Standard system headers needed for sockets ---- */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>    /* socket(), bind(), listen(), accept(), connect() */
#include <netinet/in.h>    /* struct sockaddr_in, htons(), htonl(), INADDR_ANY */
#include <arpa/inet.h>     /* inet_ntoa() - converts IP address to string */
#include <netdb.h>         /* gethostbyname() - resolves hostnames */

/* ---- Message types exchanged between client and server ---- */
/* The client and server send short text messages to communicate.   */
/* These are the possible messages the server sends back:           */
#define MSG_UPDATE_AVAILABLE  "UPDATE_AVAILABLE"   /* Server: you are outdated  */
#define MSG_UP_TO_DATE        "UP_TO_DATE"         /* Server: you are current   */
#define MSG_OK                "OK"                 /* Server: general success   */
#define MSG_ERROR             "ERROR"              /* Server: something failed  */

/* ---- Buffer sizes ---- */
#define BUFFER_SIZE    1024   /* General read/write buffer size in bytes */
#define VERSION_SIZE     32   /* Max length of a version string */

#define MSG_AUTH_OK      "AUTH_OK"    
#define MSG_AUTH_FAILED  "AUTH_FAILED"

/*
 * setup_server_socket():
 *   Creates a TCP socket, binds it to the given port, and starts listening.
 *   Returns the listening socket file descriptor (>0) on success, -1 on failure.
 *   Port number comes from the config file.
 */
int setup_server_socket(int port);

/*
 * connect_to_server():
 *   Creates a TCP socket and connects it to the server at server_ip:port.
 *   Returns the connected socket file descriptor (>0) on success, -1 on failure.
 */
int connect_to_server(const char *server_ip, int port);

/*
 * send_message():
 *   Sends a null-terminated string (message) over the socket.
 *   Uses writen() style loop to make sure ALL bytes are sent.
 *   Returns 0 on success, -1 on failure.
 */
int send_message(int sockfd, const char *message);

/*
 * receive_message():
 *   Reads one line (up to buffer_size-1 bytes) from the socket into buffer.
 *   Strips the trailing newline if present.
 *   Returns number of bytes read (>0) on success, 0 if connection closed, -1 on error.
 */
int receive_message(int sockfd, char *buffer, int buffer_size);

/*
 * send_file():
 *   Opens the file at file_path and sends its contents over the socket.
 *   First sends the file size (as a text number), then the raw bytes.
 *   Returns 0 on success, -1 on failure.
 */
int send_file(int sockfd, const char *file_path);

/*
 * receive_file():
 *   Receives a file from the socket and saves it to save_path.
 *   First reads the file size, then reads that many bytes and writes them to disk.
 *   Returns 0 on success, -1 on failure.
 */
int receive_file(int sockfd, const char *save_path);

#endif /* NETWORK_H */