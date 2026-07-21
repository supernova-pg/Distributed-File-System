/**
 * @file ns_handlers.h
 * @brief Dispatch handlers for Name Server incoming messages.
 */

#ifndef DDS_NS_HANDLERS_H
#define DDS_NS_HANDLERS_H

#include "protocol.h"
#include <sys/select.h>

/**
 * Main message router. Identifies the message type and forwards it
 * to the appropriate handler function.
 */
void ns_handle_message(int sock, msg_header_t *hdr, fd_set *master_set);

/**
 * Handle a Storage Server disconnect event. Removes it from active lists,
 * initiates failover if needed.
 */
void ns_handle_ss_disconnect(int sock, fd_set *master_set);

/**
 * Handle a Client disconnect event.
 */
void ns_handle_client_disconnect(int sock, fd_set *master_set);

#endif /* DDS_NS_HANDLERS_H */
