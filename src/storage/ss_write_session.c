/**
 * @file ss_write_session.c
 * @brief Write session management and atomic editing logic implementation.
 */

#include "common.h"
#include "ss_write_session.h"
#include "ss_fileops.h"

write_session_t g_write_sessions[MAX_CONNECTIONS];

void ss_write_session_init(void) {
    for (int i = 0; i < MAX_CONNECTIONS; i++)
        g_write_sessions[i].active = 0;
}

/* Find the sentence node at the given index (1-based). */
static sentence_node_t *get_sentence_by_index(sentence_node_t *head, int idx) {
    sentence_node_t *curr = head;
    int current_idx = 1;
    while (curr) {
        if (current_idx == idx) return curr;
        curr = curr->next;
        current_idx++;
    }
    return NULL;
}

/* Check if a sentence is currently locked by any other session. */
static int is_sentence_locked(const char *filename, int idx) {
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (g_write_sessions[i].active &&
            strcmp(g_write_sessions[i].filename, filename) == 0 &&
            g_write_sessions[i].sentence_idx == idx) {
            return 1;
        }
    }
    return 0;
}

void ss_write_session_start(int client_sock, const char *filename, int sentence_idx) {
    if (is_sentence_locked(filename, sentence_idx)) {
        send_header(client_sock, MSG_ERR_LOCKED);
        return;
    }

    active_doc_t *doc = doc_load_active(filename, g_storage_path);
    if (!doc) {
        send_header(client_sock, MSG_ERR_NOT_FOUND);
        return;
    }

    sentence_node_t *target = get_sentence_by_index(doc->doc_head, sentence_idx);
    if (!target) {
        doc_release_active(doc);
        send_header(client_sock, MSG_ERR_BAD_SENTENCE);
        return;
    }

    doc->users_editing++;
    
    g_write_sessions[client_sock].active = 1;
    g_write_sessions[client_sock].client_sock = client_sock;
    strncpy(g_write_sessions[client_sock].filename, filename, MAX_FILENAME_LEN);
    g_write_sessions[client_sock].sentence_idx = sentence_idx;
    g_write_sessions[client_sock].target_sentence = target;

    send_header(client_sock, MSG_OK_LOCKED);
}

void ss_write_session_update(int client_sock, int word_idx, const char *content) {
    if (!g_write_sessions[client_sock].active) {
        send_header(client_sock, MSG_ERR);
        return;
    }

    sentence_node_t *target = g_write_sessions[client_sock].target_sentence;
    word_node_t *curr = target->word_head;
    word_node_t *prev = NULL;
    int current_idx = 1;

    /* Navigate to insertion point */
    while (curr && current_idx < word_idx) {
        prev = curr;
        curr = curr->next;
        current_idx++;
    }

    if (current_idx < word_idx && word_idx != 1) {
        send_header(client_sock, MSG_ERR);
        return;
    }

    /* Insert new word */
    word_node_t *new_node = doc_create_word(content);
    
    if (prev == NULL) {
        new_node->next = target->word_head;
        target->word_head = new_node;
    } else {
        new_node->next = prev->next;
        prev->next = new_node;
    }

    send_ok(client_sock);
}

void ss_write_session_commit(int nm_sock, int client_sock) {
    if (!g_write_sessions[client_sock].active) {
        send_header(client_sock, MSG_ERR);
        return;
    }

    write_session_t *sess = &g_write_sessions[client_sock];
    int doc_idx = doc_find_active(sess->filename);
    if (doc_idx != -1) {
        active_doc_t *doc = &g_active_docs[doc_idx];
        
        /* Save backup for undo */
        char cp_path[1024];
        snprintf(cp_path, sizeof(cp_path), "%s/%s.bak", g_storage_path, sess->filename);
        doc_flush_to_disk(doc->doc_head, cp_path);

        /* Flush main file */
        doc_flush_to_disk(doc->doc_head, doc->original_path);
        
        /* Send metadata update to NS */
        ss_file_send_metadata(nm_sock, sess->filename);
        
        doc_release_active(doc);
    }

    sess->active = 0;
    send_ok(client_sock);
}

void ss_write_session_abort(int client_sock) {
    if (g_write_sessions[client_sock].active) {
        int doc_idx = doc_find_active(g_write_sessions[client_sock].filename);
        if (doc_idx != -1) {
            doc_release_active(&g_active_docs[doc_idx]);
        }
        g_write_sessions[client_sock].active = 0;
    }
}
