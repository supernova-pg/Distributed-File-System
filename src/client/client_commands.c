/**
 * @file client_commands.c
 * @brief Implementation of every user-facing client command.
 *
 * Each function communicates with the Name Server over the persistent
 * connection and, when necessary, establishes direct connections to
 * Storage Servers via client_network.c helpers.
 */

#include "common.h"
#include "client_commands.h"
#include "client_network.h"
#include <netinet/in.h>

/* ───────────── Metadata Display Helpers ──────────────────────── */

/* Print the table header for long-format file views. */
static void print_view_header(void) {
    printf("-------------------------------------------------------------------------------------\n");
    printf("| %-20s | %-12s | %-6s | %-6s | %-6s | %-19s |\n",
           "Filename", "Owner", "Size", "Words", "Chars", "Last Accessed");
    printf("-------------------------------------------------------------------------------------\n");
}

/* Print one row of a long-format file view. */
static void print_view_row(payload_file_metadata_t *m) {
    char timebuf[32];
    strftime(timebuf, sizeof(timebuf), "%Y-%m-%d %H:%M:%S", localtime(&m->accessed_at));
    printf("| %-20s | %-12s | %-6ld | %-6d | %-6d | %s |\n",
           m->filename, m->owner, m->file_size,
           m->word_count, m->char_count, timebuf);
}

/* Print one row of a full info display (includes both timestamps). */
static void print_info_row(payload_file_metadata_t *m) {
    char modbuf[32], accbuf[32];
    strftime(modbuf, sizeof(modbuf), "%Y-%m-%d %H:%M:%S", localtime(&m->modified_at));
    strftime(accbuf, sizeof(accbuf), "%Y-%m-%d %H:%M:%S", localtime(&m->accessed_at));
    printf("| %-20s | %-12s | %-6ld | %-6d | %-6d | %s | %s |\n",
           m->filename, m->owner, m->file_size,
           m->word_count, m->char_count, modbuf, accbuf);
}

/* Print a horizontal divider line. */
static void print_divider(void) {
    printf("------------------------------------------------------"
           "------------------------------------------------------\n");
}

/* ──────────────────── File Commands ──────────────────────────── */

/* Create a new file on the distributed system. */
void cmd_create(int ns_sock, const char *filename) {
    send_filename_request(ns_sock, MSG_CREATE, filename);
    msg_header_t resp;
    recv(ns_sock, &resp, sizeof(resp), 0);
    if (resp.type == MSG_OK)
        printf("File '%s' created.\n", filename);
    else if (resp.type == MSG_ERR_FILE_EXISTS)
        printf("Error: '%s' already exists.\n", filename);
    else
        printf("Error: file creation failed.\n");
}

/* Read a file by asking the NS for its storage location. */
void cmd_read(int ns_sock, const char *filename) {
    send_filename_request(ns_sock, MSG_READ, filename);
    msg_header_t resp;
    recv(ns_sock, &resp, sizeof(resp), 0);
    if (resp.type == MSG_READ_LOCATION) {
        payload_location_t loc;
        recv(ns_sock, &loc, sizeof(loc), 0);
        read_file_from_storage(filename, loc.ss_ip, loc.ss_port);
    } else if (resp.type == MSG_ERR_NOT_FOUND) {
        printf("Error: '%s' not found.\n", filename);
    } else if (resp.type == MSG_ERR_ACCESS_DENIED) {
        printf("Error: access denied.\n");
    } else {
        printf("Error: read request failed.\n");
    }
}

/* Write to a file by acquiring a sentence lock via the SS. */
void cmd_write(int ns_sock, const char *filename, int sentence_idx) {
    send_filename_request(ns_sock, MSG_WRITE, filename);
    msg_header_t resp;
    recv(ns_sock, &resp, sizeof(resp), 0);
    if (resp.type == MSG_READ_LOCATION) {
        payload_location_t loc;
        recv(ns_sock, &loc, sizeof(loc), 0);
        write_file_to_storage(filename, sentence_idx, loc.ss_ip, loc.ss_port);
    } else if (resp.type == MSG_ERR_NOT_FOUND) {
        printf("Error: '%s' not found.\n", filename);
    } else if (resp.type == MSG_ERR_ACCESS_DENIED) {
        printf("Error: write access denied.\n");
    } else {
        printf("Error: write request rejected.\n");
    }
}

/* Delete a file (owner only). */
void cmd_delete(int ns_sock, const char *filename) {
    send_filename_request(ns_sock, MSG_DELETE, filename);
    msg_header_t resp;
    recv(ns_sock, &resp, sizeof(resp), 0);
    if (resp.type == MSG_OK)
        printf("'%s' deleted.\n", filename);
    else if (resp.type == MSG_ERR_NOT_FOUND)
        printf("Error: file not found.\n");
    else if (resp.type == MSG_ERR_ACCESS_DENIED)
        printf("Error: only the owner can delete this file.\n");
    else
        printf("Error: deletion failed.\n");
}

/* Undo the last write operation on a file. */
void cmd_undo(int ns_sock, const char *filename) {
    send_filename_request(ns_sock, MSG_UNDO, filename);
    msg_header_t resp;
    recv(ns_sock, &resp, sizeof(resp), 0);
    if (resp.type == MSG_OK)
        printf("Undo successful for '%s'.\n", filename);
    else if (resp.type == MSG_ERR_NOT_FOUND)
        printf("Error: file not found.\n");
    else if (resp.type == MSG_ERR_ACCESS_DENIED)
        printf("Error: write access required.\n");
    else
        printf("Error: undo failed.\n");
}

/* Stream a file word-by-word from the SS. */
void cmd_stream(int ns_sock, const char *filename) {
    send_filename_request(ns_sock, MSG_STREAM, filename);
    msg_header_t resp;
    recv(ns_sock, &resp, sizeof(resp), 0);
    if (resp.type == MSG_READ_LOCATION) {
        payload_location_t loc;
        recv(ns_sock, &loc, sizeof(loc), 0);
        stream_file_from_storage(filename, loc.ss_ip, loc.ss_port);
    } else if (resp.type == MSG_ERR_NOT_FOUND) {
        printf("Error: '%s' not found.\n", filename);
    } else {
        printf("Error: stream request failed.\n");
    }
}

/* ──────────────── User Listing ───────────────────────────────── */

/* List all connected users. */
void cmd_list_users(int ns_sock) {
    send_header(ns_sock, MSG_LIST_USERS);
    msg_header_t resp;
    recv(ns_sock, &resp, sizeof(resp), 0);
    if (resp.type == MSG_LIST_USERS_HDR) {
        payload_user_list_hdr_t hdr;
        recv(ns_sock, &hdr, sizeof(hdr), 0);
        printf("--- Active Users (%d) ---\n", hdr.user_count);
        for (int i = 0; i < hdr.user_count; i++) {
            payload_user_list_item_t item;
            recv(ns_sock, &item, sizeof(item), 0);
            printf("  - %s\n", item.username);
        }
    }
}

/* ──────────────── View & Info ────────────────────────────────── */

/* View files visible to the current user, with optional flags. */
void cmd_view(int ns_sock, const char *flags) {
    payload_view_request_t vr;
    vr.show_all    = 0;
    vr.long_format = 0;
    if (flags) {
        if (strstr(flags, "a")) vr.show_all    = 1;
        if (strstr(flags, "l")) vr.long_format = 1;
    }

    msg_header_t hdr;
    hdr.type         = MSG_VIEW_FILES;
    hdr.payload_size = sizeof(vr);
    send(ns_sock, &hdr, sizeof(hdr), 0);
    send(ns_sock, &vr, sizeof(vr), 0);

    recv(ns_sock, &hdr, sizeof(hdr), 0);
    payload_view_header_t vh;
    recv(ns_sock, &vh, sizeof(vh), 0);

    if (vr.long_format) print_view_header();
    else printf("--- Files (%d) ---\n", vh.file_count);

    for (int i = 0; i < vh.file_count; i++) {
        recv(ns_sock, &hdr, sizeof(hdr), 0);
        if (hdr.type == MSG_VIEW_ITEM_SHORT) {
            payload_view_item_short_t item;
            recv(ns_sock, &item, sizeof(item), 0);
            printf("  %s\n", item.filename);
        } else if (hdr.type == MSG_VIEW_ITEM_LONG) {
            payload_file_metadata_t meta;
            recv(ns_sock, &meta, sizeof(meta), 0);
            print_view_row(&meta);
            /* Consume the access list if present */
            if (meta.access_count > 0) {
                access_entry_t discard[MAX_ACCESS_ENTRIES];
                recv(ns_sock, discard, sizeof(access_entry_t) * meta.access_count, 0);
            }
        }
    }
    if (vr.long_format) print_divider();
}

/* Show detailed info for a specific file. */
void cmd_info(int ns_sock, const char *filename) {
    send_filename_request(ns_sock, MSG_FILE_INFO, filename);
    msg_header_t resp;
    recv(ns_sock, &resp, sizeof(resp), 0);
    if (resp.type == MSG_FILE_INFO_RESP) {
        payload_file_metadata_t meta;
        recv(ns_sock, &meta, sizeof(meta), 0);
        print_divider();
        printf("| %-20s | %-12s | %-6s | %-6s | %-6s | %-19s | %-19s |\n",
               "Filename", "Owner", "Size", "Words", "Chars",
               "Modified", "Accessed");
        print_divider();
        print_info_row(&meta);
        print_divider();

        if (meta.access_count > 0) {
            printf("Permissions:\n");
            access_entry_t list[MAX_ACCESS_ENTRIES];
            recv(ns_sock, list, sizeof(access_entry_t) * meta.access_count, 0);
            for (int i = 0; i < meta.access_count; i++) {
                printf("  - %s (%s)\n", list[i].username,
                       list[i].level == PERM_READ ? "Read" : "Read/Write");
            }
        } else {
            printf("Permissions: (none)\n");
        }
    } else if (resp.type == MSG_ERR_NOT_FOUND) {
        printf("Error: file not found.\n");
    } else if (resp.type == MSG_ERR_ACCESS_DENIED) {
        printf("Error: access denied.\n");
    }
}

/* ──────────────── Access Control ─────────────────────────────── */

/* Grant access to a user on a file (owner only). */
void cmd_add_access(int ns_sock, const char *flag, const char *filename,
                    const char *target_user) {
    payload_access_change_t req;
    strncpy(req.filename, filename, MAX_FILENAME_LEN);
    strncpy(req.username, target_user, MAX_USERNAME_LEN);
    req.level = (strcmp(flag, "-W") == 0) ? PERM_READ_WRITE : PERM_READ;

    msg_header_t hdr;
    hdr.type         = MSG_GRANT_ACCESS;
    hdr.payload_size = sizeof(req);
    send(ns_sock, &hdr, sizeof(hdr), 0);
    send(ns_sock, &req, sizeof(req), 0);

    recv(ns_sock, &hdr, sizeof(hdr), 0);
    if (hdr.type == MSG_OK)
        printf("Access granted to %s.\n", target_user);
    else if (hdr.type == MSG_ERR_ACCESS_DENIED)
        printf("Error: only the owner can modify access.\n");
    else
        printf("Error: access change failed.\n");
}

/* Revoke access from a user on a file (owner only). */
void cmd_remove_access(int ns_sock, const char *filename,
                       const char *target_user) {
    payload_access_change_t req;
    strncpy(req.filename, filename, MAX_FILENAME_LEN);
    strncpy(req.username, target_user, MAX_USERNAME_LEN);
    req.level = PERM_NONE;

    msg_header_t hdr;
    hdr.type         = MSG_REVOKE_ACCESS;
    hdr.payload_size = sizeof(req);
    send(ns_sock, &hdr, sizeof(hdr), 0);
    send(ns_sock, &req, sizeof(req), 0);

    recv(ns_sock, &hdr, sizeof(hdr), 0);
    if (hdr.type == MSG_OK)
        printf("Access revoked for %s.\n", target_user);
    else if (hdr.type == MSG_ERR_ACCESS_DENIED)
        printf("Error: only the owner can revoke access.\n");
    else
        printf("Error: revoke failed.\n");
}

/* Request access to a file from its owner. */
void cmd_request_access(int ns_sock, const char *flag, const char *filename,
                        const char *current_user) {
    payload_access_request_t req;
    strncpy(req.filename, filename, MAX_FILENAME_LEN);
    strncpy(req.requester, current_user, MAX_USERNAME_LEN);
    req.requested_level = (strcmp(flag, "-W") == 0) ? PERM_READ_WRITE : PERM_READ;

    msg_header_t hdr;
    hdr.type         = MSG_REQUEST_ACCESS;
    hdr.payload_size = sizeof(req);
    send(ns_sock, &hdr, sizeof(hdr), 0);
    send(ns_sock, &req, sizeof(req), 0);

    recv(ns_sock, &hdr, sizeof(hdr), 0);
    if (hdr.type == MSG_OK)
        printf("Access request submitted.\n");
    else if (hdr.type == MSG_ERR_NOT_FOUND)
        printf("Error: file not found.\n");
    else
        printf("Error: request failed.\n");
}

/* Check pending access requests for files owned by the current user. */
void cmd_check_requests(int ns_sock) {
    msg_header_t hdr;
    hdr.type         = MSG_CHECK_REQUESTS;
    hdr.payload_size = 0;
    send(ns_sock, &hdr, sizeof(hdr), 0);

    recv(ns_sock, &hdr, sizeof(hdr), 0);
    if (hdr.type != MSG_REQUEST_LIST_RESP) {
        printf("Error: could not retrieve requests.\n");
        return;
    }

    payload_request_list_hdr_t list_hdr;
    recv(ns_sock, &list_hdr, sizeof(list_hdr), 0);

    if (list_hdr.count == 0) {
        printf("No pending requests.\n");
        return;
    }

    /* Read all requests first */
    payload_request_item_t *items = malloc(sizeof(payload_request_item_t) * list_hdr.count);
    for (int i = 0; i < list_hdr.count; i++)
        recv(ns_sock, &items[i], sizeof(items[i]), 0);

    printf("\n=== Pending Requests (%d) ===\n", list_hdr.count);

    for (int i = 0; i < list_hdr.count; i++) {
        char datebuf[64];
        strftime(datebuf, sizeof(datebuf), "%Y-%m-%d %H:%M:%S",
                 localtime(&items[i].created_at));

        printf("\n[%d] ID: %d\n", i + 1, items[i].request_id);
        printf("    File:      %s\n", items[i].filename);
        printf("    Requester: %s\n", items[i].requester);
        printf("    Level:     %s\n",
               items[i].requested_level == PERM_READ_WRITE ? "WRITE" : "READ");
        printf("    Date:      %s\n", datebuf);
        printf("    Approve? (yes/no): ");
        fflush(stdout);

        char answer[16];
        if (fgets(answer, sizeof(answer), stdin) == NULL) break;
        answer[strcspn(answer, "\n")] = 0;

        msg_header_t dec_hdr;
        payload_request_decision_t dec;
        dec.request_id = items[i].request_id;
        dec_hdr.payload_size = sizeof(dec);

        if (strcmp(answer, "yes") == 0) {
            dec_hdr.type = MSG_APPROVE_REQUEST;
        } else {
            dec_hdr.type = MSG_DENY_REQUEST;
        }

        send(ns_sock, &dec_hdr, sizeof(dec_hdr), 0);
        send(ns_sock, &dec, sizeof(dec), 0);
        recv(ns_sock, &dec_hdr, sizeof(dec_hdr), 0);

        printf("    -> %s\n",
               dec_hdr.type == MSG_OK
                   ? (strcmp(answer, "yes") == 0 ? "Approved" : "Denied")
                   : "Failed");
    }

    printf("\n=== Done ===\n");
    free(items);
}

/* ──────────────────── Remote Execution ───────────────────────── */

/* Execute a script on the server and display its output. */
void cmd_exec(int ns_sock, const char *filename) {
    send_filename_request(ns_sock, MSG_EXEC, filename);
    printf("--- Running '%s' ---\n", filename);

    msg_header_t hdr;
    while (1) {
        if (recv(ns_sock, &hdr, sizeof(hdr), 0) <= 0) {
            printf("Error: disconnected during execution.\n");
            break;
        }
        if (hdr.type == MSG_EXEC_OUTPUT) {
            payload_exec_output_t out;
            recv(ns_sock, &out, sizeof(out), 0);
            printf("%s", out.line);
            fflush(stdout);
        } else if (hdr.type == MSG_EXEC_DONE) {
            break;
        } else if (hdr.type == MSG_ERR_NOT_FOUND) {
            printf("Error: file not found.\n"); break;
        } else if (hdr.type == MSG_ERR_ACCESS_DENIED) {
            printf("Error: no execution permissions.\n"); break;
        } else {
            printf("Error: execution failed.\n"); break;
        }
    }
    printf("--- Done ---\n");
}

/* ───────────────── Folder Operations ─────────────────────────── */

/* Create a new folder on a storage server. */
void cmd_create_folder(int ns_sock, const char *dirname) {
    msg_header_t hdr;
    hdr.type         = MSG_CREATE_FOLDER;
    hdr.payload_size = sizeof(payload_folder_t);
    send(ns_sock, &hdr, sizeof(hdr), 0);

    payload_folder_t req;
    strncpy(req.folder_name, dirname, MAX_FILENAME_LEN);
    send(ns_sock, &req, sizeof(req), 0);

    recv(ns_sock, &hdr, sizeof(hdr), 0);
    if (hdr.type == MSG_OK) printf("Folder '%s' created.\n", dirname);
    else printf("Error: folder creation failed.\n");
}

/* Move a file into a folder. */
void cmd_move_file(int ns_sock, const char *filename, const char *dirname) {
    msg_header_t hdr;
    hdr.type         = MSG_MOVE_FILE;
    hdr.payload_size = sizeof(payload_move_file_t);
    send(ns_sock, &hdr, sizeof(hdr), 0);

    payload_move_file_t req;
    strncpy(req.filename, filename, MAX_FILENAME_LEN);
    strncpy(req.folder_name, dirname, MAX_FILENAME_LEN);
    send(ns_sock, &req, sizeof(req), 0);

    recv(ns_sock, &hdr, sizeof(hdr), 0);
    if (hdr.type == MSG_OK)
        printf("Moved '%s' into '%s'.\n", filename, dirname);
    else if (hdr.type == MSG_ERR_NOT_FOUND)
        printf("Error: file or folder not found.\n");
    else if (hdr.type == MSG_ERR_ACCESS_DENIED)
        printf("Error: only the owner can move files.\n");
    else
        printf("Error: move failed.\n");
}

/* List the contents of a folder. */
void cmd_view_folder(int ns_sock, const char *dirname) {
    msg_header_t hdr;
    hdr.type         = MSG_VIEW_FOLDER;
    hdr.payload_size = sizeof(payload_folder_t);
    send(ns_sock, &hdr, sizeof(hdr), 0);

    payload_folder_t req;
    strncpy(req.folder_name, dirname, MAX_FILENAME_LEN);
    send(ns_sock, &req, sizeof(req), 0);

    recv(ns_sock, &hdr, sizeof(hdr), 0);
    if (hdr.type == MSG_VIEW_FILES_HDR) {
        payload_view_header_t vh;
        recv(ns_sock, &vh, sizeof(vh), 0);
        printf("Contents of '%s' (%d files):\n", dirname, vh.file_count);
        for (int i = 0; i < vh.file_count; i++) {
            recv(ns_sock, &hdr, sizeof(hdr), 0);
            if (hdr.type == MSG_VIEW_ITEM_SHORT) {
                payload_view_item_short_t item;
                recv(ns_sock, &item, sizeof(item), 0);
                printf("  - %s\n", item.filename);
            }
        }
    } else {
        printf("Error: could not list folder.\n");
    }
}

/* ─────────────── Checkpoint Operations ───────────────────────── */

/* Create a named checkpoint for a file. */
void cmd_checkpoint(int ns_sock, const char *filename, const char *tag) {
    msg_header_t hdr;
    hdr.type         = MSG_CHECKPOINT_CREATE;
    hdr.payload_size = sizeof(payload_checkpoint_t);
    send(ns_sock, &hdr, sizeof(hdr), 0);

    payload_checkpoint_t req;
    strncpy(req.filename, filename, MAX_FILENAME_LEN);
    strncpy(req.tag, tag, MAX_CHECKPOINT_TAG);
    send(ns_sock, &req, sizeof(req), 0);

    recv(ns_sock, &hdr, sizeof(hdr), 0);
    if (hdr.type == MSG_OK)
        printf("Checkpoint '%s' saved for '%s'.\n", tag, filename);
    else
        printf("Error: checkpoint failed.\n");
}

/* View the content of a checkpoint. */
void cmd_view_checkpoint(int ns_sock, const char *filename, const char *tag) {
    msg_header_t hdr;
    hdr.type         = MSG_CHECKPOINT_VIEW;
    hdr.payload_size = sizeof(payload_checkpoint_t);
    send(ns_sock, &hdr, sizeof(hdr), 0);

    payload_checkpoint_t req;
    strncpy(req.filename, filename, MAX_FILENAME_LEN);
    strncpy(req.tag, tag, MAX_CHECKPOINT_TAG);
    send(ns_sock, &req, sizeof(req), 0);

    recv(ns_sock, &hdr, sizeof(hdr), 0);
    if (hdr.type == MSG_SS_FILE_READY) {
        printf("\n=== Checkpoint '%s' of '%s' ===\n", tag, filename);
        char buf[4096];
        int remaining = hdr.payload_size;
        while (remaining > 0) {
            int n = recv(ns_sock, buf,
                         (remaining < (int)sizeof(buf)) ? remaining : (int)sizeof(buf), 0);
            if (n <= 0) break;
            fwrite(buf, 1, n, stdout);
            remaining -= n;
        }
        printf("\n=== End ===\n");
    } else {
        printf("Error: checkpoint not found.\n");
    }
}

/* Revert a file to a previous checkpoint. */
void cmd_revert(int ns_sock, const char *filename, const char *tag) {
    msg_header_t hdr;
    hdr.type         = MSG_CHECKPOINT_REVERT;
    hdr.payload_size = sizeof(payload_checkpoint_t);
    send(ns_sock, &hdr, sizeof(hdr), 0);

    payload_checkpoint_t req;
    strncpy(req.filename, filename, MAX_FILENAME_LEN);
    strncpy(req.tag, tag, MAX_CHECKPOINT_TAG);
    send(ns_sock, &req, sizeof(req), 0);

    recv(ns_sock, &hdr, sizeof(hdr), 0);
    if (hdr.type == MSG_OK)
        printf("Reverted '%s' to checkpoint '%s'.\n", filename, tag);
    else
        printf("Error: revert failed.\n");
}

/* List all checkpoints for a file. */
void cmd_list_checkpoints(int ns_sock, const char *filename) {
    msg_header_t hdr;
    hdr.type         = MSG_CHECKPOINT_LIST;
    hdr.payload_size = sizeof(payload_checkpoint_list_req_t);
    send(ns_sock, &hdr, sizeof(hdr), 0);

    payload_checkpoint_list_req_t req;
    strncpy(req.filename, filename, MAX_FILENAME_LEN);
    send(ns_sock, &req, sizeof(req), 0);

    recv(ns_sock, &hdr, sizeof(hdr), 0);
    if (hdr.type == MSG_CHECKPOINT_LIST_RESP) {
        payload_checkpoint_list_hdr_t ch;
        recv(ns_sock, &ch, sizeof(ch), 0);
        printf("Checkpoints for '%s' (%d):\n", filename, ch.count);
        for (int i = 0; i < ch.count; i++) {
            payload_checkpoint_item_t item;
            recv(ns_sock, &item, sizeof(item), 0);
            char datebuf[64];
            strftime(datebuf, sizeof(datebuf), "%Y-%m-%d %H:%M:%S",
                     localtime(&item.created_at));
            printf("  [%d] %s  (%s)\n", i + 1, item.tag, datebuf);
        }
    } else {
        printf("Error: could not list checkpoints.\n");
    }
}
