#ifndef SERVER_H
#define SERVER_H

#define DEFAULT_SERVER_PORT 8080
#define BUFFER_SIZE 65536

/* Starts the pure C HTTP server on specified port */
int start_web_server(int port, const char *webDir);

#endif /* SERVER_H */
