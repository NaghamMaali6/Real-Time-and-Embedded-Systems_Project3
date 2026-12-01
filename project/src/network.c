/* ============================================================
 * File: network.c
 * Description: Implementation of all socket/network functions.
 *              - socket() -> bind() -> listen() -> accept() for server
 *              - socket() -> connect() for client
 *              - writen() loop to guarantee all bytes are sent
 *              - readLine() style to read one line at a time
 * ============================================================ */

#include "network.h" 
#include "logs.h"       /* For log_event() */

/* ------------------------------------------------------------------
 * setup_server_socket()
 *
 * This is what the server calls at startup.
 * Steps :
 *   1. socket()  - create a TCP socket
 *   2. setsockopt() - allow port reuse (avoids "address already in use")
 *   3. bind()    - attach the socket to our port
 *   4. listen()  - start accepting connection requests
 *
 * Returns: the listening socket fd on success, -1 on any failure
 * ------------------------------------------------------------------ */
int setup_server_socket(int port)
{
    int orig_sock;               /* The main listening socket descriptor */
    struct sockaddr_in serv_adr; /* Struct holding our address/port info */
    int opt = 1;                 /* Option value for setsockopt (enable=1) */

    /* Step 1: Create a TCP socket (AF_INET=IPv4, SOCK_STREAM=TCP) */
    if ( (orig_sock = socket(AF_INET, SOCK_STREAM, 0)) < 0 ) {
        perror("setup_server_socket(): socket() failed");
        return -1;  /* Return -1 so caller can handle the error */
    }

    /* Step 2: Allow reuse of the port right after the server stops.
     * Without this, you'd have to wait ~1 minute before restarting. */
    if ( setsockopt(orig_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0 ) {
        perror("setup_server_socket(): setsockopt() failed");
        close(orig_sock);   /* Close the socket we just opened */
        return -1;
    }

    /* Step 3: Fill in the server address struct*/
    memset(&serv_adr, 0, sizeof(serv_adr));          /* Zero out the struct */
    serv_adr.sin_family      = AF_INET;               /* IPv4 */
    serv_adr.sin_addr.s_addr = htonl(INADDR_ANY);    /* Listen on ALL interfaces */
    serv_adr.sin_port        = htons(port);           /* htons = host-to-network byte order */

    /* Step 4: Bind the socket to our address and port */
    if ( bind(orig_sock, (struct sockaddr *) &serv_adr, sizeof(serv_adr)) < 0 ) {
        perror("setup_server_socket(): bind() failed");
        close(orig_sock);
        return -1;
    }

    /* Step 5: Start listening. Max 10 clients in the waiting queue. */
    /* 10 for better concurrency */
    if ( listen(orig_sock, 10) < 0 ) //max pending connections waiting in kernel queue = 10
    {
        perror("setup_server_socket(): listen() failed");
        close(orig_sock);
        return -1;
    }

    /* All good - return the listening socket to the caller */
    return orig_sock;
}

/* ------------------------------------------------------------------
 * connect_to_server()
 *
 * This is what the client calls to reach the server.
 * Steps (mirror of server setup):
 *   1. Resolve the server hostname to an IP address
 *   2. socket() - create a TCP socket
 *   3. connect() - establish the connection
 *
 * Returns: connected socket fd on success, -1 on failure
 * ------------------------------------------------------------------ */
int connect_to_server(const char *server_ip, int port)
{
    int sockfd;                   /* The socket we will connect with */
    struct sockaddr_in serv_adr;  /* Server's address info */
    struct hostent *host;         /* Used to look up the server by hostname */

    /* Step 1: Resolve the server address (supports hostnames like "localhost") */
    host = gethostbyname(server_ip);
    if ( host == NULL ) {
        fprintf(stderr, "connect_to_server(): cannot resolve host '%s'\n", server_ip);
        return -1;
    }

    /* Step 2: Create a TCP socket for the client */
    if ( (sockfd = socket(AF_INET, SOCK_STREAM, 0)) < 0 ) {
        perror("connect_to_server(): socket() failed");
        return -1;
    }

    /* Step 3: Fill in the server address struct */
    memset(&serv_adr, 0, sizeof(serv_adr));
    serv_adr.sin_family = AF_INET;
    serv_adr.sin_port   = htons(port);
    /* Copy the resolved IP address from gethostbyname into the struct */
    memcpy(&serv_adr.sin_addr, host->h_addr_list[0], host->h_length);

    /* Step 4: Connect to the server */
    if ( connect(sockfd, (struct sockaddr *) &serv_adr, sizeof(serv_adr)) < 0 ) {
        perror("connect_to_server(): connect() failed");
        close(sockfd);
        return -1;
    }

    return sockfd;  /* Return the connected socket descriptor */
}

/* ------------------------------------------------------------------
 * send_message()
 *
 * Sends a text message followed by a newline over the socket.
 * Uses a write loop to guarantee
 * ALL bytes are sent even if write() sends less than requested.
 *
 * Returns: 0 on success, -1 on failure
 * ------------------------------------------------------------------ */
int send_message(int sockfd, const char *message)
{
    char buf[BUFFER_SIZE];          /* Local copy with newline appended */
    int  total_len;                 /* Total bytes to send */
    int  bytes_sent = 0;            /* How many bytes we've sent so far */
    int  n;                         /* Return value of write() */

    /* Build the string: message + newline character */
    /* The newline lets the receiver know the message is complete */
    snprintf(buf, sizeof(buf), "%s\n", message);
    total_len = strlen(buf);

    /* write() might not send all bytes in one call, so we loop */
    while ( bytes_sent < total_len ) {
        n = write(sockfd, buf + bytes_sent, total_len - bytes_sent);

        if ( n < 0 ) {
            if ( errno == EINTR )  /* Interrupted by signal - just retry */
                continue;
            perror("send_message(): write() failed");
            return -1;
        }

        bytes_sent += n;  /* Track progress */
    }

    return 0;  /* Success: all bytes were sent */
}

/* ------------------------------------------------------------------
 * receive_message()
 *
 * Reads one line (ending at '\n') from the socket into buffer.
 * readLine() function which reads char-by-char.
 * Strips the trailing newline before returning.
 *
 * Returns: number of bytes read, 0 if connection closed, -1 on error
 * ------------------------------------------------------------------ */
int receive_message(int sockfd, char *buffer, int buffer_size)
{
    int  i = 0;    /* Position in the buffer */
    char c;        /* One character at a time */
    int  n;        /* Return value of read() */

    /* -- read one char at a time -- */
    while ( i < buffer_size - 1 ) {
        n = read(sockfd, &c, 1);  /* Read exactly one byte */

        if ( n == 1 ) {
            if ( c == '\n' )      /* Stop at newline (end of message) */
                break;
            buffer[i++] = c;      /* Store the character */
        }
        else if ( n == 0 ) {
            /* Connection was closed by the other side */
            break;
        }
        else {
            /* n < 0 means error */
            if ( errno == EINTR )  /* Signal interrupted us - retry */
                continue;
            perror("receive_message(): read() failed");
            return -1;
        }
    }

    buffer[i] = '\0';  /* Null-terminate the string */
    return i;           /* Return number of bytes read */
}

/* ------------------------------------------------------------------
 * send_file()
 *
 * Sends a file over the socket in two steps:
 *   Step 1: Send the file size as a text number (so receiver knows when to stop)
 *   Step 2: Send the raw file bytes in chunks
 *
 * Returns: 0 on success, -1 on failure
 * ------------------------------------------------------------------ */
int send_file(int sockfd, const char *file_path)
{
    FILE   *fp;                     /* File handle */
    char    buf[BUFFER_SIZE];       /* Chunk of file data */
    long    file_size;              /* Total file size in bytes */
    char    size_msg[64];           /* Text representation of file size */
    int     bytes_read;             /* Bytes read from file in this chunk */
    int     bytes_written;          /* Bytes written to socket */
    int     total_written;          /* Running total for write loop */

    /* Open the file for reading in binary mode */
    fp = fopen(file_path, "rb");
    if ( fp == NULL ) {
        perror("send_file(): fopen() failed");
        return -1;
    }

    /* Get the file size by seeking to end and asking position */
    fseek(fp, 0, SEEK_END);
    file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);  /* Seek back to beginning */

    if ( file_size < 0 ) {
        fprintf(stderr, "send_file(): file is empty or size unknown\n");
        fclose(fp);
        return -1;
    }

    /* Step 1: Send the file size as a text number so the receiver knows
     * exactly how many bytes to expect */
    snprintf(size_msg, sizeof(size_msg), "%ld", file_size);
    if ( send_message(sockfd, size_msg) < 0 ) {
        fclose(fp);
        return -1;
    }

    /* Step 2: Read the file in chunks and send each chunk */
    while ( (bytes_read = fread(buf, 1, sizeof(buf), fp)) > 0 ) {

        /* Write loop: keep writing until all bytes_read are sent */
        total_written = 0;
        while ( total_written < bytes_read ) {
            bytes_written = write(sockfd, buf + total_written,
                                  bytes_read - total_written);
            if ( bytes_written <= 0 ) {
                if ( errno == EINTR ) continue;
                perror("send_file(): write() failed");
                fclose(fp);
                return -1;
            }
            total_written += bytes_written;  // Update how many bytes we've sent from this chunk
        }
    }

    fclose(fp);
    return 0;  /* File was sent successfully */
}

/* ------------------------------------------------------------------
 * receive_file()
 *
 * Receives a file from the socket in two steps:
 *   Step 1: Read the file size (text number) so we know how much to read
 *   Step 2: Read exactly that many bytes and write them to the output file
 *
 * Returns: 0 on success, -1 on failure
 * ------------------------------------------------------------------ */
int receive_file(int sockfd, const char *save_path)
{
    FILE   *fp;                  /* Output file handle */
    char    size_msg[64];        /* Buffer to receive the file size string */
    long    file_size;           /* Expected number of bytes */
    long    total_received = 0;  /* How many bytes we have received so far */
    char    buf[BUFFER_SIZE];    /* Receive buffer */
    int     to_read;             /* How many bytes to read in this call */
    int     bytes_read;          /* Return value of read() */

    /* Step 1: Receive the file size */
    if ( receive_message(sockfd, size_msg, sizeof(size_msg)) <= 0 ) {
        fprintf(stderr, "receive_file(): failed to receive file size\n");
        return -1;
    }
    file_size = atol(size_msg);  /* Convert text to number */

    if ( file_size <= 0 ) {
        fprintf(stderr, "receive_file(): invalid file size received: %ld\n", file_size);
        return -1;
    }

    /* Open the output file for writing in binary mode */
    fp = fopen(save_path, "wb");
    if ( fp == NULL ) {
        perror("receive_file(): fopen() failed");
        return -1;
    }

    /* Step 2: Read exactly file_size bytes from the socket */
    while ( total_received < file_size ) {
        /* Don't read more than what fits in our buffer */
        to_read = (int)( (file_size - total_received) < (long)BUFFER_SIZE
                          ? (file_size - total_received)
                          : (long)BUFFER_SIZE );

        bytes_read = read(sockfd, buf, to_read);

        if ( bytes_read < 0 ) {
            if ( errno == EINTR ) continue;  /* Retry on signal interrupt */
            perror("receive_file(): read() failed");
            fclose(fp);
            return -1;
        }
        else if ( bytes_read == 0 ) {
            /* Connection closed before we got all bytes */
            fprintf(stderr, "receive_file(): connection closed prematurely\n");
            fclose(fp);
            return -1;
        }

        /* Write the received bytes to the output file */
        fwrite(buf, 1, bytes_read, fp);
        total_received += bytes_read;
    }

    fclose(fp);
    return 0;  /* File was received and saved successfully */
}