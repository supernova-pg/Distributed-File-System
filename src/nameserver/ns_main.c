/**
 * @file ns_main.c
 * @brief Entry point for the Name Server.
 *
 * Sets up the listening socket, runs the select() event loop, and
 * manages client/storage server connections and heartbeat intervals.
 */

#include "common.h"
#include "ns_catalog.h"
#include "ns_handlers.h"
#include "ns_fault.h"
#include <netinet/in.h>
#include <sys/time.h>

#define HEARTBEAT_INTERVAL 5

int main(void) {
    /* Set up global log file */
    g_log_file = fopen("ns.log", "a");
    if (!g_log_file) fatal_error("fopen ns.log");

    log_event("--- Name Server Started ---");

    catalog_init();

    /* Set up listening socket */
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) fatal_error("socket");

    int yes = 1;
    if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(int)) < 0)
        fatal_error("setsockopt");

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(NAMESERVER_PORT);

    if (bind(listener, (struct sockaddr *)&addr, sizeof(addr)) < 0)
        fatal_error("bind");
    if (listen(listener, 10) < 0)
        fatal_error("listen");

    log_event("Listening for connections on port %d...", NAMESERVER_PORT);

    fd_set master_set, read_set;
    FD_ZERO(&master_set);
    FD_SET(listener, &master_set);
    int fdmax = listener;

    time_t last_heartbeat_check = time(NULL);

    /* ─────────── Event Loop ─────────── */
    while (1) {
        read_set = master_set;

        /* Use a timeout to allow heartbeat checks */
        struct timeval tv;
        tv.tv_sec  = 1;
        tv.tv_usec = 0;

        int sel = select(fdmax + 1, &read_set, NULL, NULL, &tv);
        if (sel < 0) fatal_error("select");

        /* Heartbeat checking logic */
        time_t now = time(NULL);
        if (now - last_heartbeat_check >= HEARTBEAT_INTERVAL) {
            for (int i = 0; i <= fdmax; i++) {
                if (g_storage_servers[i].active) {
                    if (now - g_storage_servers[i].last_heartbeat > HEARTBEAT_INTERVAL * 2) {
                        g_storage_servers[i].missed_heartbeats++;
                        if (g_storage_servers[i].missed_heartbeats > 3) {
                            log_event("SS %s timed out (missed %d heartbeats)",
                                      g_storage_servers[i].ss_id,
                                      g_storage_servers[i].missed_heartbeats);
                            ns_handle_ss_disconnect(i, &master_set);
                        } else {
                            send_header(i, MSG_SS_HEARTBEAT);
                        }
                    } else {
                        send_header(i, MSG_SS_HEARTBEAT);
                    }
                }
            }
            last_heartbeat_check = now;
        }

        /* Read ready sockets */
        for (int i = 0; i <= fdmax; i++) {
            if (FD_ISSET(i, &read_set)) {
                if (i == listener) {
                    /* New connection */
                    struct sockaddr_in client_addr;
                    socklen_t addrlen = sizeof(client_addr);
                    int newfd = accept(listener, (struct sockaddr *)&client_addr, &addrlen);
                    if (newfd < 0) {
                        perror("accept");
                    } else {
                        FD_SET(newfd, &master_set);
                        if (newfd > fdmax) fdmax = newfd;
                        log_event("New connection on socket %d from %s",
                                  newfd, inet_ntoa(client_addr.sin_addr));
                    }
                } else {
                    /* Incoming message */
                    msg_header_t hdr;
                    int n = recv(i, &hdr, sizeof(hdr), 0);
                    if (n <= 0) {
                        /* Disconnect */
                        if (g_storage_servers[i].active)
                            ns_handle_ss_disconnect(i, &master_set);
                        else
                            ns_handle_client_disconnect(i, &master_set);
                    } else {
                        /* Dispatch to handler */
                        log_event("Received header: type=%d, payload_size=%d on sock=%d", hdr.type, hdr.payload_size, i);
                        ns_handle_message(i, &hdr, &master_set);
                        log_event("Finished ns_handle_message");
                    }
                }
            }
        }
    }

    return 0;
}
