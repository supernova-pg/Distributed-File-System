/**
 * @file ns_access.c
 * @brief Permission model and access request queue.
 */

#include "common.h"
#include "ns_access.h"

/* ─────────── Global Access Request State ─────────────────────── */

pending_request_t g_access_requests[MAX_PENDING_REQUESTS];
int               g_next_request_id = 1;

/* ─────────── Permission Helpers ──────────────────────────────── */

/* Determine the permission level for a user on a specific file. */
permission_t get_permission(file_record_t *file, const char *username) {
    if (strcmp(file->owner, username) == 0)
        return PERM_READ_WRITE;

    for (int i = 0; i < file->access_count; i++) {
        if (strcmp(file->access_list[i].username, username) == 0)
            return file->access_list[i].level;
    }
    return PERM_NONE;
}

/* Check if a user can read a file. */
int has_read_access(file_record_t *file, const char *username) {
    return get_permission(file, username) >= PERM_READ;
}

/* Check if a user can write to a file. */
int has_write_access(file_record_t *file, const char *username) {
    return get_permission(file, username) == PERM_READ_WRITE;
}

/* ─────────── Full Metadata Sender ────────────────────────────── */

/* Build and send a payload_file_metadata_t to a client socket. */
void send_full_metadata(int sock, file_record_t *file) {
    msg_header_t hdr;
    hdr.payload_size = sizeof(payload_file_metadata_t);

    payload_file_metadata_t meta;
    strncpy(meta.filename, file->filename, MAX_FILENAME_LEN);
    strncpy(meta.owner, file->owner, MAX_USERNAME_LEN);
    meta.file_size    = file->file_size;
    meta.word_count   = file->word_count;
    meta.char_count   = file->char_count;
    meta.modified_at  = file->modified_at;
    meta.accessed_at  = file->accessed_at;
    meta.access_count = file->access_count;

    /* Use active==1 as "normal send", active==2 means "VIEW_ITEM_LONG" */
    if (file->active == 1) {
        hdr.type     = MSG_VIEW_ITEM_LONG;
        file->active = 2;  /* Signal that we used the view path */
    } else {
        hdr.type = MSG_FILE_INFO_RESP;
    }

    send(sock, &hdr, sizeof(hdr), 0);
    send(sock, &meta, sizeof(meta), 0);

    if (meta.access_count > 0)
        send(sock, file->access_list,
             sizeof(access_entry_t) * meta.access_count, 0);
}
