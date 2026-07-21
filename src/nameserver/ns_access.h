/**
 * @file ns_access.h
 * @brief Permission checking and access request management for the Name Server.
 */

#ifndef DDS_NS_ACCESS_H
#define DDS_NS_ACCESS_H

#include "ns_catalog.h"

/* ─────────── Access Request Queue ────────────────────────────── */

#define MAX_PENDING_REQUESTS 1000

typedef struct {
    int          active;
    int          id;
    char         filename[MAX_FILENAME_LEN];
    char         requester[MAX_USERNAME_LEN];
    permission_t level;
    time_t       created_at;
} pending_request_t;

extern pending_request_t g_access_requests[MAX_PENDING_REQUESTS];
extern int               g_next_request_id;

/* ─────────── Permission Helpers ──────────────────────────────── */

/** Get the permission level a user has on a file. */
permission_t get_permission(file_record_t *file, const char *username);

/** Return 1 if the user has at least read access. */
int has_read_access(file_record_t *file, const char *username);

/** Return 1 if the user has read-write access. */
int has_write_access(file_record_t *file, const char *username);

/** Send a full metadata payload to a client socket. */
void send_full_metadata(int sock, file_record_t *file);

#endif /* DDS_NS_ACCESS_H */
