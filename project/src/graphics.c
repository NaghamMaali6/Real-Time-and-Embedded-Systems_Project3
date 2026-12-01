/* ============================================================
 * File: graphics.c
 * Description: OpenGL/GLUT server status display.
 *
 * Simple elegant display 
 *
 * ============================================================ */

#include "graphics.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>        /* For running GLUT in its own thread */
#include <unistd.h>         
#include <time.h>       //for time functions
#include <math.h>      // For sin() function used in pulsing effect

/* OpenGL/GLUT headers */
#include <GL/glut.h>        /* GLUT window management and event loop */

/* ---- Shared display state (updated by server, read by display) ---- */
/* We protect these with a mutex since threads write and GLUT reads them */
static int   g_connected_clients = 0;   /* Number of currently connected clients */
static int   g_latest_version    = 0;   /* Current server version */
static char  g_last_msg[256]     = "Server starting..."; /* Last event message */
static int   g_server_running    = 1;   /* 1=running, 0=stopped (for status dot) */

/* Mutex to protect the display state variables */
static pthread_mutex_t display_mutex = PTHREAD_MUTEX_INITIALIZER;

/* Window dimensions */
#define WIN_WIDTH  900
#define WIN_HEIGHT 400

#define MAX_EVENTS 10  /* Max number of recent events to keep for display */

static int g_total_connections = 0;  // Total connections since server start, for display purposes

static time_t g_start_time;  // Record the server start time for uptime display

static int g_network_pulse = 0;  // A simple counter to create a pulsing effect for the network activity indicator

static char g_event_history[MAX_EVENTS][128];  // Circular buffer to store recent event messages for display

static int g_event_count = 0;  // Number of events currently stored in the history buffer

static void add_event_no_lock(const char *msg)  // Internal helper to add an event message to the history buffer without locking (caller must hold display_mutex)
{
    int i;

    if(g_event_count < MAX_EVENTS)  // If we haven't filled the history buffer yet, just add the new message at the end
    {
        strncpy(g_event_history[g_event_count], msg, sizeof(g_event_history[0])-1);  // Copy the new event message into the history buffer at the current count index

        g_event_history[g_event_count][sizeof(g_event_history[0])-1] = '\0';  // Ensure null-termination of the message

        g_event_count++;  // Increment the count of events in the history buffer
    }
    else
    {
        for(i=0;i<MAX_EVENTS-1;i++)  // Shift all existing messages up by one position to make room for the new message at the end
        {
            strcpy(g_event_history[i], g_event_history[i+1]);  // Move the message from the next index to the current index
        }

        strncpy(g_event_history[MAX_EVENTS-1], msg, sizeof(g_event_history[0])-1);  // Copy the new event message into the last position of the history buffer

        g_event_history[MAX_EVENTS-1][sizeof(g_event_history[0])-1] = '\0';  // Ensure null-termination of the new message
    }
}

void trigger_network_pulse(void)  // Called by server.c to trigger a visual pulse for network activity
{
    pthread_mutex_lock(&display_mutex);  // Lock the mutex to safely update the network pulse counter

    g_network_pulse = 20;  // Set the pulse counter to a positive value to indicate recent network activity

    pthread_mutex_unlock(&display_mutex);  // Unlock the mutex after updating the pulse counter
}

void update_total_connections(void)  // Called by server.c when a new client connects to increment the total connections count for display
{
    pthread_mutex_lock(&display_mutex);  // Lock the mutex to safely update the total connections count

    g_total_connections++;  // Increment the total connections count

    pthread_mutex_unlock(&display_mutex);  // Unlock the mutex after updating the count
}

/* ------------------------------------------------------------------
 * draw_text()
 *
 * Helper to render a string at position (x, y) using a GLUT font.
 * GLUT_BITMAP_9_BY_15 is a clean monospace font, readable at any size.
 * ------------------------------------------------------------------ */
static void draw_text(float x, float y, const char *text)
{
    int i;
    /* Move the "pen" to position (x, y) in our 2D coordinate space */
    glRasterPos2f(x, y);

    /* Draw each character of the string */
    for ( i = 0; text[i] != '\0'; i++ ) {
        glutBitmapCharacter(GLUT_BITMAP_9_BY_15, text[i]);
    }
}

/* ------------------------------------------------------------------
 * display_callback()
 *
 * This function is called by GLUT every time the window needs to be redrawn. 
 * We read the shared state (under mutex) and draw it.
 * ------------------------------------------------------------------ */
static void display_callback(void)
{
    char  line[512];         /* Buffer for formatted text lines */
    int   clients_copy;      /* Local copy of display state */
    int   version_copy;  // Local copy of latest version for display
    char  msg_copy[256];  // Local copy of last message for display
    int   running_copy;  // Local copy of server running status for display
    int total_copy;  // Local copy of total connections for display

    /* Read the shared state safely under the mutex */
    pthread_mutex_lock(&display_mutex);  // Lock the mutex to safely read the shared display state
    clients_copy = g_connected_clients;  // Make local copies of the shared state to minimize time holding the mutex
    version_copy = g_latest_version;  // Local copy of latest version for display
    strncpy(msg_copy, g_last_msg, sizeof(msg_copy) - 1);  // Copy the last message into a local buffer for display
    msg_copy[sizeof(msg_copy) - 1] = '\0';  // Ensure null-termination of the message copy
    running_copy = g_server_running;  // Local copy of server running status for display
    pthread_mutex_unlock(&display_mutex);  // Unlock the mutex after copying the state
    pthread_mutex_lock(&display_mutex);  // Lock the mutex to safely read the total connections count for display
    total_copy = g_total_connections;  // Local copy of total connections for display
    pthread_mutex_unlock(&display_mutex);  // Unlock the mutex after copying the total connections count

    /* Clear the screen with a dark background */
    glClear(GL_COLOR_BUFFER_BIT);

    /* ---- Draw title ---- */
    glColor3f(0.3f, 0.8f, 1.0f);   /* Light blue */
    draw_text(20, 370, "=== Software Update Server - Status Monitor ===");

    /* ---- Draw horizontal separator line ---- */
    glColor3f(0.4f, 0.4f, 0.4f);  /* Gray */
    glBegin(GL_LINES);  // Draw a horizontal line across the window to separate the title from the status info
        glVertex2f(20, 355);
        glVertex2f(620, 355);
    glEnd();

    /* ---- Server status dot (circle approximation via polygon) ---- */
    /* Green = running, Red = stopped */
    if ( running_copy ) {
        glColor3f(0.0f, 1.0f, 0.0f);  /* Bright green */
        draw_text(20, 330, "Status: [RUNNING]");
    }
    else {
        glColor3f(1.0f, 0.0f, 0.0f);  /* Bright red */
        draw_text(20, 330, "Status: [STOPPED]");
    }

    /* ---- Latest version ---- */
    glColor3f(1.0f, 1.0f, 0.5f);  /* Yellow */
    snprintf(line, sizeof(line), "Latest Software Version: %d", version_copy);
    draw_text(20, 300, line);

    /* ---- Active clients ---- */
    glColor3f(0.5f, 1.0f, 0.5f);  /* Light green */
    snprintf(line, sizeof(line), "Active Clients:  %d", clients_copy);
    draw_text(20, 270, line);

    /* ---- Client count bar (visual bar chart) ---- */
    /* Draw a rectangle whose width represents number of clients */
    /* Max bar = 500px wide = 20 clients */
    {
        float bar_width;
        int   max_display = 20;   /* Scale: 20 clients = full bar */

        /* Empty bar background */
        glColor3f(0.15f, 0.15f, 0.15f);

        glBegin(GL_QUADS);
            glVertex2f(120, 245);
            glVertex2f(620, 245);
            glVertex2f(620, 260);
            glVertex2f(120, 260);
        glEnd();

        /* Bright green for the filled portion */
        if ( clients_copy > 0 ) {
            bar_width = (clients_copy > max_display ? max_display : clients_copy)
                        * (500.0f / max_display);
            glColor3f(0.0f, 0.9f, 0.3f);
            glBegin(GL_QUADS);
                glVertex2f(120,             245);
                glVertex2f(120 + bar_width, 245);
                glVertex2f(120 + bar_width, 260);
                glVertex2f(120,             260);
            glEnd();
        }
    }

    /* Network activity pulse */
    if(g_network_pulse > 0)
    {
        float alpha;

        alpha = g_network_pulse / 20.0f;  // Calculate alpha for pulsing effect (0.0 to 1.0)

        glColor3f(0.0f, 0.5f + alpha * 0.5f, 1.0f);  // Brighten the blue color based on the pulse counter to create a pulsing effect

        glBegin(GL_QUADS);  // Draw a rectangle in the top-right corner to indicate recent network activity

            glVertex2f(640, 245);
            glVertex2f(700, 245);
            glVertex2f(700, 285);
            glVertex2f(640, 285);

        glEnd();  // Draw the rectangle

        glColor3f(1.0f,1.0f,1.0f);  // White text for the label
        draw_text(645,260,"NET");  // Label the network activity indicator
    }

    /* ---- Last event message ---- */
    glColor3f(0.9f, 0.7f, 0.3f);  /* Orange */
    draw_text(20, 220, "Last Event:");
    glColor3f(1.0f, 1.0f, 1.0f);  /* White */
    /* Truncate very long messages to fit on screen */
    if ( strlen(msg_copy) > 75 )
        msg_copy[75] = '\0';
    draw_text(20, 200, msg_copy);
    glColor3f(0.3f, 0.9f, 1.0f);

    snprintf(line,
         sizeof(line),
         "Total Connections: %d",
         total_copy);

    draw_text(20, 170, line);

    long uptime;
    int hours;
    int mins;
    int secs;

    uptime = time(NULL) - g_start_time;  // Calculate uptime in seconds

    hours = uptime / 3600;  // Calculate hours
    mins  = (uptime % 3600) / 60;  // Calculate minutes
    secs  = uptime % 60;  // Calculate seconds

    snprintf(line, sizeof(line), "Uptime: %02d:%02d:%02d", hours, mins, secs);  // Format uptime as HH:MM:SS

    glColor3f(1.0f,0.8f,0.4f);  // Light orange for uptime
    draw_text(20,120,line);  // Draw the uptime line

    /* ---- Instructions at bottom ---- */
    glColor3f(0.5f, 0.5f, 0.5f);  /* Gray */
    draw_text(20, 30, "Press ESC or Q to quit the display window.");

    time_t now;
    struct tm *tm_info;
    char time_str[64];

    time(&now);  // Get the current time
    tm_info = localtime(&now);  // Convert to local time structure

    strftime(time_str, sizeof(time_str), "%H:%M:%S", tm_info);  // Format time as HH:MM:SS

    glColor3f(0.6f, 0.8f, 1.0f);  // Light blue for current time
    draw_text(520, 370, time_str);  // Draw the current time in the top-right corner

    /* ==========================
     * Event History
     * ========================== */

    glColor3f(1.0f,0.8f,0.2f);
    draw_text(420,220,"Recent Events:");

    {
        int i;
        int y = 200;

        pthread_mutex_lock(&display_mutex);

        for(i = g_event_count - 1; i >= 0; i--)
        {
            glColor3f(0.9f,0.9f,0.9f);

            draw_text(420, y, g_event_history[i]);
            y -= 20;

            if(y < 60)
                break;
        }

        pthread_mutex_unlock(&display_mutex);
    }

    /* Swap buffers: show the frame we just drew */
    glutSwapBuffers();
}

/* ------------------------------------------------------------------
 * reshape_callback()
 *
 * Called when the window is resized. We reset the coordinate system
 * so (0,0) is bottom-left and (WIN_WIDTH, WIN_HEIGHT) is top-right.
 * This makes positioning text easy.
 * ------------------------------------------------------------------ */
static void reshape_callback(int w, int h)
{
    if ( h == 0 ) h = 1;  /* Avoid division by zero */

    glViewport(0, 0, w, h);  /* Use the entire window area */

    /* Set up a 2D projection: our coordinate space = window pixels */
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, WIN_WIDTH, 0, WIN_HEIGHT);  /* Left, Right, Bottom, Top */

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

/* ------------------------------------------------------------------
 * keyboard_callback()
 *
 * Handle keyboard input: ESC or 'q' closes the display window.
 * ------------------------------------------------------------------ */
static void keyboard_callback(unsigned char key, int x, int y)
{
    (void)x;
    (void)y;
    if ( key == 27 || key == 'q' || key == 'Q' ) {
        /* 27 is the ASCII code for ESC */
        printf("[Graphics] Display window closed by user.\n");
        exit(0);  /* Exit the whole program when user closes the window */
    }
}

/* ------------------------------------------------------------------
 * timer_callback()
 *
 * Called every 500ms to trigger a redraw.
 * This keeps the display "live" without busy-waiting.
 * ------------------------------------------------------------------ */
static void timer_callback(int value)
{
    (void)value;

    pthread_mutex_lock(&display_mutex);  // Lock the mutex to safely update the network pulse counter

    if(g_network_pulse > 0)  // If the pulse counter is active, decrement it to create a fading effect
        g_network_pulse--;

    pthread_mutex_unlock(&display_mutex);  // Unlock the mutex after updating the pulse counter

    glutPostRedisplay();                   /* Mark the window as needing a redraw */
    glutTimerFunc(100, timer_callback, 0); /* Schedule next call in 100ms */
}



/* ------------------------------------------------------------------
 * init_graphics()
 *
 * Sets up GLUT: create window, register callbacks.
 * Call this before start_graphics_loop().
 * ------------------------------------------------------------------ */
void init_graphics(int *argc, char **argv)
{
    g_start_time = time(NULL);  // Record the start time for uptime display
    
    /* Initialize GLUT - must be first GLUT call */
    glutInit(argc, argv);

    /* Double-buffered window to avoid flickering */
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);

    /* Window size and position */
    glutInitWindowSize(WIN_WIDTH, WIN_HEIGHT);
    glutInitWindowPosition(100, 100);

    /* Create the window with a title */
    glutCreateWindow("Software Update Server Monitor");

    /* Set the background color to near-black */
    glClearColor(0.05f, 0.05f, 0.1f, 1.0f);

    /* Register our callback functions */
    glutDisplayFunc(display_callback);    /* Called to draw the window */
    glutReshapeFunc(reshape_callback);    /* Called when window resizes */
    glutKeyboardFunc(keyboard_callback);  /* Called on key press */

    /* Start the timer to refresh display every 100ms */
    glutTimerFunc(100, timer_callback, 0);

    printf("[Graphics] OpenGL display window initialized.\n");
}

void start_graphics_loop(void)
{
    printf("[Graphics] Starting GLUT main loop...\n");
    glutMainLoop();  // This call blocks and runs the event loop until the window is closed
}

/* ------------------------------------------------------------------
 * update_display_status()
 *
 * Called by server logic to update what the display shows.
 * Thread-safe via mutex.
 * ------------------------------------------------------------------ */
void update_display_status(int connected_clients, int version, const char *last_msg)
{
    pthread_mutex_lock(&display_mutex);  // Lock the mutex to safely update the display state

    g_connected_clients = connected_clients;
    g_latest_version    = version;

    if ( last_msg != NULL ) 
    {
        strncpy(g_last_msg, last_msg, sizeof(g_last_msg) - 1);  // Copy the last message safely
        g_last_msg[sizeof(g_last_msg) - 1] = '\0';  // Ensure null-termination
        add_event_no_lock(last_msg);  // Add the new event message to the history buffer without locking again since we're already holding the mutex
    }

    pthread_mutex_unlock(&display_mutex);  // Unlock the mutex after updating the display state
}