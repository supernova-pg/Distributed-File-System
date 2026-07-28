/**
 * @file ss_main.c
 * @brief Entry point for the Storage Server.
 *
 * Connects to the Name Server, registers local files, and handles
 * incoming requests from both the Name Server and Clients.
 */

#include "common.h"
#include "ss_fileops.h"
#include "ss_metadata.h"
#include "ss_document.h"
#include "ss_checkpoint.h"
#include "ss_write_session.h"
#include <netinet/in.h>
#include <sys/stat.h>

/* Global variables */
static int g_nm_sock = -1;
static int g_client_port = 8081;

/* ─────────── Storage Server Logic ────────────────────────────── */

static void handle_client_connection(int client_sock, fd_set *master_set) {
    msg_header_t hdr;
    if (recv(client_sock, &hdr, sizeof(hdr), 0) <= 0) {
        ss_write_session_abort(client_sock);
        close(client_sock);
        FD_CLR(client_sock, master_set);
        return;
    }

    switch (hdr.type) {
        case MSG_CLIENT_READ: {
            payload_filename_t req;
            recv(client_sock, &req, sizeof(req), 0);
            ss_file_send(client_sock, req.filename);
            break;
        }
        case MSG_CLIENT_STREAM: {
            payload_filename_t req;
            recv(client_sock, &req, sizeof(req), 0);
            ss_file_stream(client_sock, req.filename);
            break;
        }
        case MSG_CLIENT_WRITE: {
            payload_client_write_t req;
            recv(client_sock, &req, sizeof(req), 0);
            ss_write_session_start(client_sock, req.filename, req.sentence_index);
            break;
        }
        case MSG_WRITE_UPDATE: {
            payload_write_update_t req;
            recv(client_sock, &req, sizeof(req), 0);
            ss_write_session_update(client_sock, req.word_index, req.content);
            break;
        }
        case MSG_WRITE_COMMIT: {
            ss_write_session_commit(g_nm_sock, client_sock);
            break;
        }
        default:
            log_event("Unknown client request type %d", hdr.type);
            break;
    }
}

static void handle_nm_connection(int nm_sock, fd_set *master_set) {
    msg_header_t hdr;
    if (recv(nm_sock, &hdr, sizeof(hdr), 0) <= 0) {
        log_event("Name Server disconnected.");
        exit(EXIT_FAILURE);
    }

    switch (hdr.type) {
        case MSG_SS_HEARTBEAT: {
            send_header(nm_sock, MSG_SS_HEARTBEAT_RESP);
            break;
        }
        case MSG_SS_CREATE: {
            payload_ss_create_t req;
            recv(nm_sock, &req, sizeof(req), 0);
            ss_file_create(req.filename);
            ss_update_file_metadata(req.filename, req.owner, NULL, 0);
            send_ok(nm_sock);
            ss_file_send_metadata(nm_sock, req.filename);
            break;
        }
        case MSG_SS_DELETE: {
            payload_filename_t req;
            recv(nm_sock, &req, sizeof(req), 0);
            char path[1024];
            snprintf(path, sizeof(path), "%s/%s", g_storage_path, req.filename);
            remove(path);
            ss_remove_file_metadata(req.filename);
            send_ok(nm_sock);
            break;
        }
        case MSG_REPLICATE_FILE: {
            payload_replicate_t req;
            recv(nm_sock, &req, sizeof(req), 0);
            ss_update_file_metadata(req.filename, req.owner, req.access_list, req.access_count);
            break;
        }
        case MSG_GET_FILE_CONTENT: {
            payload_sync_file_t req;
            recv(nm_sock, &req, sizeof(req), 0);
            char path[1024];
            snprintf(path, sizeof(path), "%s/%s", g_storage_path, req.filename);
            FILE *f = fopen(path, "rb");
            long size = 0;
            if (f) {
                fseek(f, 0, SEEK_END);
                size = ftell(f);
                rewind(f);
            }
            send(nm_sock, &size, sizeof(size), 0);
            if (size > 0 && f) {
                char buf[FILE_BUFFER_SIZE];
                size_t n;
                while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
                    send(nm_sock, buf, n, 0);
            }
            if (f) fclose(f);
            break;
        }
        case MSG_SS_CHECKPOINT_CREATE: {
            payload_checkpoint_t req;
            recv(nm_sock, &req, sizeof(req), 0);
            ss_checkpoint_create(nm_sock, req.filename, req.tag);
            break;
        }
        case MSG_SS_CHECKPOINT_VIEW: {
            payload_checkpoint_t req;
            recv(nm_sock, &req, sizeof(req), 0);
            ss_checkpoint_view(nm_sock, req.filename, req.tag);
            break;
        }
        case MSG_SS_CHECKPOINT_REVERT: {
            payload_checkpoint_t req;
            recv(nm_sock, &req, sizeof(req), 0);
            ss_checkpoint_revert(nm_sock, nm_sock, req.filename, req.tag);
            break;
        }
        case MSG_SS_CHECKPOINT_LIST: {
            payload_checkpoint_list_req_t req;
            recv(nm_sock, &req, sizeof(req), 0);
            ss_checkpoint_list(nm_sock, req.filename);
            break;
        }
        case MSG_SYNC_FROM_BACKUP: {
            payload_sync_file_t req;
            recv(nm_sock, &req, sizeof(req), 0);
            long size;
            recv(nm_sock, &size, sizeof(size), 0);
            
            char path[1024];
            snprintf(path, sizeof(path), "%s/%s", g_storage_path, req.filename);
            FILE *f = fopen(path, "wb");
            
            if (size > 0) {
                char *buf = malloc(size);
                int received = 0;
                while (received < size) {
                    int n = recv(nm_sock, buf + received, size - received, 0);
                    if (n <= 0) break;
                    received += n;
                }
                if (f) {
                    fwrite(buf, 1, size, f);
                    fclose(f);
                }
                free(buf);
            } else if (f) {
                fclose(f);
            }
            ss_file_send_metadata(nm_sock, req.filename);
            break;
        }
        default:
            log_event("Unhandled NM message %d", hdr.type);
            if (hdr.payload_size > 0) {
                char dummy[hdr.payload_size];
                recv(nm_sock, dummy, hdr.payload_size, 0);
            }
            break;
    }
}

/* ─────────── Main Entry ──────────────────────────────────────── */

int main(int argc, char *argv[]) {
    char ns_ip[MAX_IP_LEN] = "127.0.0.1";
    if (argc >= 2) strncpy(ns_ip, argv[1], sizeof(ns_ip) - 1);
    if (argc >= 3) g_client_port = atoi(argv[2]);

    g_log_file = fopen("ss.log", "a");
    if (!g_log_file) fatal_error("fopen ss.log");

    log_event("--- Storage Server Started ---");

    /* Initialize subsystems */
    doc_init_pool();
    ss_write_session_init();
    ss_checkpoint_init();
    
    struct stat st;
    if (stat(g_storage_path, &st) == -1) mkdir(g_storage_path, 0755);

    ss_load_metadata();

    /* Connect to Name Server */
    g_nm_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (g_nm_sock < 0) fatal_error("socket");

    struct sockaddr_in nm_addr;
    memset(&nm_addr, 0, sizeof(nm_addr));
    nm_addr.sin_family = AF_INET;
    nm_addr.sin_port   = htons(NAMESERVER_PORT);
    if (inet_pton(AF_INET, ns_ip, &nm_addr.sin_addr) <= 0) fatal_error("inet_pton");
    if (connect(g_nm_sock, (struct sockaddr *)&nm_addr, sizeof(nm_addr)) < 0)
        fatal_error("connect to name server");

    log_event("Connected to Name Server at %s.", ns_ip);

    /* Setup Client Listener */
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) fatal_error("socket");

    int yes = 1;
    if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(int)) < 0)
        fatal_error("setsockopt");

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(g_client_port);
    if (bind(listener, (struct sockaddr *)&addr, sizeof(addr)) < 0)
        fatal_error("bind client port");
    if (listen(listener, 10) < 0)
        fatal_error("listen");

    log_event("Listening for clients on port %d...", g_client_port);

    /* Register with NM */
    char files[MAX_FILES_SYSTEM][MAX_FILENAME_LEN];
    int count = ss_scan_directory(files, MAX_FILES_SYSTEM);

    msg_header_t hdr;
    hdr.type = MSG_SS_REGISTER;
    hdr.payload_size = sizeof(payload_ss_register_t);

    payload_ss_register_t reg;
    strncpy(reg.ss_ip, "127.0.0.1", MAX_IP_LEN);
    reg.client_port = g_client_port;
    reg.file_count  = count;

    send(g_nm_sock, &hdr, sizeof(hdr), 0);
    send(g_nm_sock, &reg, sizeof(reg), 0);

    for (int i = 0; i < count; i++) {
        payload_file_item_t item;
        memset(&item, 0, sizeof(item));
        strncpy(item.filename, files[i], MAX_FILENAME_LEN);
        
        char owner[MAX_USERNAME_LEN];
        int acount = 0;
        if (!ss_get_file_metadata(files[i], owner, item.access_list, &acount)) {
            strcpy(owner, "admin"); /* Fallback */
            ss_update_file_metadata(files[i], owner, NULL, 0);
        }
        strncpy(item.owner, owner, MAX_USERNAME_LEN);
        item.access_count = acount;

        send(g_nm_sock, &item, sizeof(item), 0);
    }
    
    recv(g_nm_sock, &hdr, sizeof(hdr), 0); /* Wait for OK */

    /* After OK, send metadata for each file safely so it routes properly in NS */
    for (int i = 0; i < count; i++) {
        ss_file_send_metadata(g_nm_sock, files[i]);
    }

    fd_set master_set, read_set;
    FD_ZERO(&master_set);
    FD_SET(listener, &master_set);
    FD_SET(g_nm_sock, &master_set);
    int fdmax = (listener > g_nm_sock) ? listener : g_nm_sock;

    /* Main Event Loop */
    while (1) {
        read_set = master_set;
        if (select(fdmax + 1, &read_set, NULL, NULL, NULL) < 0) fatal_error("select");

        for (int i = 0; i <= fdmax; i++) {
            if (FD_ISSET(i, &read_set)) {
                if (i == listener) {
                    struct sockaddr_in client_addr;
                    socklen_t addrlen = sizeof(client_addr);
                    int newfd = accept(listener, (struct sockaddr *)&client_addr, &addrlen);
                    if (newfd > 0) {
                        FD_SET(newfd, &master_set);
                        if (newfd > fdmax) fdmax = newfd;
                        log_event("New client connected on sock %d", newfd);
                    }
                } else if (i == g_nm_sock) {
                    handle_nm_connection(i, &master_set);
                } else {
                    handle_client_connection(i, &master_set);
                }
            }
        }
    }
    return 0;
}
