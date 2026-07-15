/**
 * @file common.h
 * @brief Shared utilities used by all three components.
 *
 * Provides timestamped logging, fatal error handling, and a helper
 * to send header-only messages over a socket.
 */

#ifndef DDS_COMMON_H
#define DDS_COMMON_H

#include "protocol.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdarg.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <time.h>

/* ─────────────────── Global Log File Handle ──────────────────── */

/**
 * Each component sets this to its own log file (e.g. "ns.log").
 * Must be assigned before calling log_event().
 */
static FILE *g_log_file = NULL;

/* ──────────────────── Timestamped Logging ─────────────────────── */

/**
 * Prints a timestamped message to both stdout and the log file.
 * Usage is identical to printf().
 */
static inline void log_event(const char *fmt, ...) {
    char timebuf[64];
    time_t now = time(NULL);
    strftime(timebuf, sizeof(timebuf), "%Y-%m-%d %H:%M:%S", localtime(&now));

    va_list args;

    /* Print to stdout */
    printf("[%s] ", timebuf);
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
    printf("\n");

    /* Print to log file */
    if (g_log_file) {
        fprintf(g_log_file, "[%s] ", timebuf);
        va_start(args, fmt);
        vfprintf(g_log_file, fmt, args);
        va_end(args);
        fprintf(g_log_file, "\n");
        fflush(g_log_file);
    }
}

/* ──────────────────── Fatal Error Exit ────────────────────────── */

/** Print an error message via perror() and terminate the process. */
static inline void fatal_error(const char *msg) {
    perror(msg);
    exit(EXIT_FAILURE);
}

/* ──────────────────── Simple Header Send ─────────────────────── */

/** Send a header-only message (no payload) on a socket. */
static inline void send_header(int sock, msg_type_t type) {
    msg_header_t hdr;
    hdr.type         = type;
    hdr.payload_size = 0;
    if (send(sock, &hdr, sizeof(hdr), 0) < 0) {
        perror("send_header");
    }
}

/** Send an MSG_OK header on a socket. */
static inline void send_ok(int sock) {
    send_header(sock, MSG_OK);
}

#endif /* DDS_COMMON_H */
