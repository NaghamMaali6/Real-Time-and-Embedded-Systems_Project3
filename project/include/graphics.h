/* ============================================================
 * File: graphics.h
 * Description: Header for the OpenGL/GLUT graphics display.
 *
 * this displays a live status window showing:
 *   - Server status (running / stopped)
 *   - Connected client count
 *   - Latest version number
 *   - Last log message
 *   - A visual bar representing the number of clients and the Active Clients count
 *   - A pulsing dot that lights up briefly whenever a new client connects 
 *   - The display is updated in real-time as clients connect and interact with the server(events history)
 * 
 * 
 * Uses GLUT (GL Utility Toolkit) which is the standard simple way to open an OpenGL window without a complex framework.
 * ============================================================ */

#ifndef GRAPHICS_H
#define GRAPHICS_H

/* ------------------------------------------------------------------
 * init_graphics()
 *
 * Sets up the GLUT window.
 * Must be called BEFORE any other graphics functions.
 * argc/argv are passed through to glutInit() (GLUT requires this).
 * ------------------------------------------------------------------ */
void init_graphics(int *argc, char **argv);

/* ------------------------------------------------------------------
 * start_graphics_loop()
 *
 * Starts the GLUT main loop in a separate pthread so it doesn't
 * block the server's accept() loop.
 * ------------------------------------------------------------------ */
void start_graphics_loop(void);

/* ------------------------------------------------------------------
 * update_display_status()
 *
 * Called by server.c or threads.c to update the numbers
 * shown in the OpenGL window.
 * Thread-safe: uses an internal mutex.
 * ------------------------------------------------------------------ */
void update_display_status(int connected_clients, int version, const char *last_msg);

void update_total_connections(void);  // Called by server.c when a new client connects to increment the total connections count for display

void trigger_network_pulse(void);  // Called by server.c to trigger a visual pulse for network activity

#endif /* GRAPHICS_H */