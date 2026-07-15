/**
 * @file client_network.c
 * @brief Direct client-to-storage-server connections for read/write/stream.
 */

#include "common.h"
#include "client_network.h"
#include <netinet/in.h>

/* ────────────── Internal: open a TCP connection to an SS ──────── */

/* Create a TCP socket and connect to a storage server. */
static int connect_to_ss(const char *ip, int port) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) fatal_error("socket (storage)");

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port);

    if (inet_pton(AF_INET, ip, &addr.sin_addr) <= 0)
        fatal_error("inet_pton (storage)");
    if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0)
        fatal_error("connect (storage)");

    return sock;
}

/* ─────────────────── Send a Filename Request ─────────────────── */

/* Send a header + filename payload to a socket. */
void send_filename_request(int sock, msg_type_t type, const char *filename) {
    msg_header_t hdr;
    hdr.type         = type;
    hdr.payload_size = sizeof(payload_filename_t);

    payload_filename_t pld;
    strncpy(pld.filename, filename, MAX_FILENAME_LEN);

    if (send(sock, &hdr, sizeof(hdr), 0) < 0) fatal_error("send header");
    if (send(sock, &pld, sizeof(pld), 0) < 0) fatal_error("send payload");
}

/* ──────────────────── One-Shot File Read ──────────────────────── */

/* Connect to the storage server, read entire file, print to stdout. */
void read_file_from_storage(const char *filename, const char *ss_ip, int ss_port) {
    printf("  -> Connecting to Storage Server at %s:%d...\n", ss_ip, ss_port);
    int sock = connect_to_ss(ss_ip, ss_port);

    send_filename_request(sock, MSG_CLIENT_READ, filename);

    msg_header_t resp;
    if (recv(sock, &resp, sizeof(resp), 0) <= 0) {
        printf("Error: storage server disconnected.\n");
        close(sock);
        return;
    }

    if (resp.type == MSG_SS_FILE_READY) {
        printf("--- Content of '%s' ---\n", filename);
        char buf[FILE_BUFFER_SIZE];
        int n;
        while ((n = recv(sock, buf, sizeof(buf), 0)) > 0)
            write(STDOUT_FILENO, buf, n);
        printf("\n--- End of '%s' ---\n", filename);
    } else if (resp.type == MSG_ERR_NOT_FOUND) {
        printf("Error: file '%s' not found on storage server.\n", filename);
    } else {
        printf("Error: unexpected response %d from storage server.\n", resp.type);
    }

    close(sock);
}

/* ──────────────────── Word-by-Word Stream ─────────────────────── */

/* Connect to the storage server and stream file contents to stdout. */
void stream_file_from_storage(const char *filename, const char *ss_ip, int ss_port) {
    printf("  -> Streaming from Storage Server at %s:%d...\n", ss_ip, ss_port);
    int sock = connect_to_ss(ss_ip, ss_port);

    send_filename_request(sock, MSG_CLIENT_STREAM, filename);

    msg_header_t resp;
    if (recv(sock, &resp, sizeof(resp), 0) <= 0) {
        printf("Error: storage server disconnected.\n");
        close(sock);
        return;
    }

    if (resp.type == MSG_SS_FILE_READY) {
        printf("--- Streaming '%s' ---\n", filename);
        char buf[FILE_BUFFER_SIZE];
        int n;
        while ((n = recv(sock, buf, sizeof(buf), 0)) > 0) {
            write(STDOUT_FILENO, buf, n);
            fflush(stdout);
        }
        printf("\n--- End of stream ---\n");
    } else if (resp.type == MSG_ERR_NOT_FOUND) {
        printf("Error: file '%s' not found.\n", filename);
    } else {
        printf("Error: unexpected response %d.\n", resp.type);
    }

    close(sock);
}

/* ────────────────── Interactive Write Session ─────────────────── */

/* Connect to a storage server and run a write session with sentence locking. */
void write_file_to_storage(const char *filename, int sentence_idx,
                           const char *ss_ip, int ss_port) {
    printf("  -> Write session with SS at %s:%d...\n", ss_ip, ss_port);
    int sock = connect_to_ss(ss_ip, ss_port);

    /* Send the CLIENT_WRITE request */
    msg_header_t hdr;
    hdr.type         = MSG_CLIENT_WRITE;
    hdr.payload_size = sizeof(payload_client_write_t);

    payload_client_write_t req;
    strncpy(req.filename, filename, MAX_FILENAME_LEN);
    req.sentence_index = sentence_idx;

    if (send(sock, &hdr, sizeof(hdr), 0) < 0) fatal_error("send write hdr");
    if (send(sock, &req, sizeof(req), 0) < 0) fatal_error("send write req");

    /* Wait for lock response */
    if (recv(sock, &hdr, sizeof(hdr), 0) <= 0) {
        printf("Error: storage server closed connection.\n");
        close(sock);
        return;
    }

    if (hdr.type == MSG_OK_LOCKED) {
        printf("Lock acquired for '%s' sentence %d.\n", filename, sentence_idx);
        printf("Format: <word_index> <content>\n");
        printf("Type 'DONE' to commit and exit.\n");

        char input[1024];
        while (1) {
            printf("(edit)> ");
            fflush(stdout);
            if (fgets(input, sizeof(input), stdin) == NULL) break;

            char *cmd = strtok(input, " \n");
            if (cmd == NULL) continue;

            /* Commit and exit */
            if (strcmp(cmd, "DONE") == 0) {
                send_header(sock, MSG_WRITE_COMMIT);
                recv(sock, &hdr, sizeof(hdr), 0);
                if (hdr.type == MSG_OK)
                    printf("Changes committed successfully.\n");
                else
                    printf("Error: commit failed (code %d).\n", hdr.type);
                break;
            }

            /* Parse word update */
            char *text = strtok(NULL, "\n");
            if (text == NULL) {
                printf("Format: <word_index> <content>\n");
                continue;
            }

            int widx = atoi(cmd);
            hdr.type         = MSG_WRITE_UPDATE;
            hdr.payload_size = sizeof(payload_write_update_t);

            payload_write_update_t upd;
            upd.word_index = widx;
            strncpy(upd.content, text, MAX_WORD_LEN);

            if (send(sock, &hdr, sizeof(hdr), 0) < 0) break;
            if (send(sock, &upd, sizeof(upd), 0) < 0) break;

            if (recv(sock, &hdr, sizeof(hdr), 0) < 0) break;

            if (hdr.type == MSG_OK) {
                printf("Edit recorded.\n");
            } else if (hdr.type == MSG_ERR) {
                printf("Error: word index %d out of bounds.\n", widx);
            } else {
                printf("Error: server returned code %d.\n", hdr.type);
            }
        }
    } else if (hdr.type == MSG_ERR_LOCKED) {
        printf("Error: sentence is locked by another user.\n");
    } else if (hdr.type == MSG_ERR_BAD_SENTENCE) {
        printf("Error: sentence index out of bounds.\n");
    } else {
        printf("Error: could not acquire lock (code %d).\n", hdr.type);
    }

    close(sock);
}
