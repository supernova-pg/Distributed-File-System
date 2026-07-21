/**
 * @file ns_fault.c
 * @brief Heartbeat monitoring, replication, and crash recovery.
 */

#include "common.h"
#include "ns_fault.h"
#include <netinet/in.h>

/* ───────────── Backup Selection ──────────────────────────────── */

/* Find an active SS that differs from the primary. */
int find_backup_ss(int primary_sock) {
    for (int i = 0; i < MAX_CONNECTIONS; i++)
        if (g_storage_servers[i].active && i != primary_sock)
            return i;
    return -1;
}

/* Count the number of currently active storage servers. */
int count_active_ss(void) {
    int count = 0;
    for (int i = 0; i < MAX_CONNECTIONS; i++)
        if (g_storage_servers[i].active) count++;
    return count;
}

/* ───────────── Replication ───────────────────────────────────── */

/* Replicate a file's metadata to a backup storage server. */
void replicate_to_backup(int backup_sock, file_record_t *file) {
    log_event("Replicating '%s' to backup SS (sock %d)", file->filename, backup_sock);

    msg_header_t hdr;
    hdr.type         = MSG_REPLICATE_FILE;
    hdr.payload_size = sizeof(payload_replicate_t);

    payload_replicate_t rep;
    strncpy(rep.filename, file->filename, MAX_FILENAME_LEN);
    strncpy(rep.owner, file->owner, MAX_USERNAME_LEN);
    rep.access_count = file->access_count;
    for (int i = 0; i < file->access_count; i++)
        rep.access_list[i] = file->access_list[i];
    rep.file_size = file->file_size;

    send(backup_sock, &hdr, sizeof(hdr), 0);
    send(backup_sock, &rep, sizeof(rep), 0);
}

/* ───────────── Recovery / Sync ───────────────────────────────── */

/* Sync a single file from its backup to a recovering SS. */
void sync_file_to_recovering(int recovering_sock, int backup_sock,
                              const char *filename) {
    log_event("Syncing '%s' from backup (sock %d) to (sock %d)",
              filename, backup_sock, recovering_sock);

    /* Request content from backup */
    msg_header_t hdr;
    hdr.type         = MSG_GET_FILE_CONTENT;
    hdr.payload_size = sizeof(payload_sync_file_t);

    payload_sync_file_t req;
    strncpy(req.filename, filename, MAX_FILENAME_LEN);

    send(backup_sock, &hdr, sizeof(hdr), 0);
    send(backup_sock, &req, sizeof(req), 0);

    /* Receive file size */
    long file_size;
    recv(backup_sock, &file_size, sizeof(file_size), 0);

    if (file_size <= 0) {
        log_event("  -> Backup has no content for '%s'", filename);
        return;
    }

    /* Receive file content */
    char *content = malloc(file_size);
    int received = 0;
    while (received < file_size) {
        int n = recv(backup_sock, content + received, file_size - received, 0);
        if (n <= 0) break;
        received += n;
    }

    /* Forward to recovering SS */
    hdr.type         = MSG_SYNC_FROM_BACKUP;
    hdr.payload_size = sizeof(payload_sync_file_t);

    send(recovering_sock, &hdr, sizeof(hdr), 0);
    send(recovering_sock, &req, sizeof(req), 0);
    send(recovering_sock, &file_size, sizeof(file_size), 0);
    send(recovering_sock, content, received, 0);

    free(content);
    log_event("  -> Sent %d bytes to recovering SS", received);
}

/* Sync all files that were owned by a dead SS to a recovering one. */
void sync_all_to_recovering(int recovering_sock) {
    for (int i = 0; i < MAX_FILES_SYSTEM; i++) {
        file_record_t *f = &g_file_catalog[i];
        if (f->active && f->backup_ss_sock > 0 &&
            g_storage_servers[f->backup_ss_sock].active) {
            sync_file_to_recovering(recovering_sock, f->backup_ss_sock,
                                     f->filename);
        }
    }
}

/* ───────────── Fetch Content (NS acts as client) ─────────────── */

/* Connect to a storage server, fetch a file's raw content. Caller frees(). */
char *fetch_file_from_ss(ss_info_t *ss, const char *filename) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) { perror("socket (fetch)"); return NULL; }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(ss->client_port);
    inet_pton(AF_INET, ss->ip, &addr.sin_addr);

    if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect (fetch)");
        close(sock);
        return NULL;
    }

    /* Send a CLI_READ request */
    msg_header_t hdr;
    hdr.type         = MSG_CLIENT_READ;
    hdr.payload_size = sizeof(payload_filename_t);

    payload_filename_t pld;
    strncpy(pld.filename, filename, MAX_FILENAME_LEN);

    send(sock, &hdr, sizeof(hdr), 0);
    send(sock, &pld, sizeof(pld), 0);

    recv(sock, &hdr, sizeof(hdr), 0);
    if (hdr.type != MSG_SS_FILE_READY) {
        close(sock);
        return NULL;
    }

    /* Read all content */
    size_t capacity = FILE_BUFFER_SIZE;
    char *buf = malloc(capacity);
    size_t total = 0;
    char chunk[FILE_BUFFER_SIZE];
    int n;

    while ((n = recv(sock, chunk, sizeof(chunk), 0)) > 0) {
        if (total + n >= capacity) {
            capacity *= 2;
            buf = realloc(buf, capacity);
        }
        memcpy(buf + total, chunk, n);
        total += n;
    }
    buf[total] = '\0';
    close(sock);
    return buf;
}
