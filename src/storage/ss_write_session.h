/**
 * @file ss_write_session.h
 * @brief Write session management and atomic editing logic.
 */

#ifndef DDS_SS_WRITE_SESSION_H
#define DDS_SS_WRITE_SESSION_H

#include "protocol.h"
#include "ss_document.h"
#include <sys/select.h>

#define MAX_CONNECTIONS FD_SETSIZE

/** Represents an active write session by a client. */
typedef struct {
    int             active;
    int             client_sock;
    char            filename[MAX_FILENAME_LEN];
    int             sentence_idx;
    sentence_node_t *target_sentence;
} write_session_t;

extern write_session_t g_write_sessions[MAX_CONNECTIONS];

/** Initialize write session structures. */
void ss_write_session_init(void);

/** Start a new write session for a client. */
void ss_write_session_start(int client_sock, const char *filename, int sentence_idx);

/** Handle a word update during an active write session. */
void ss_write_session_update(int client_sock, int word_idx, const char *content);

/** Commit the changes, flush to disk, and end the session. */
void ss_write_session_commit(int nm_sock, int client_sock);

/** Terminate a session without saving (e.g. on disconnect). */
void ss_write_session_abort(int client_sock);

#endif /* DDS_SS_WRITE_SESSION_H */
