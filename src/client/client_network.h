/**
 * @file client_network.h
 * @brief Declarations for direct client-to-storage-server operations.
 */

#ifndef DDS_CLIENT_NETWORK_H
#define DDS_CLIENT_NETWORK_H

#include "protocol.h"

/**
 * Connect to a storage server, send a filename request, and print
 * the file contents to stdout (one-shot read).
 */
void read_file_from_storage(const char *filename, const char *ss_ip, int ss_port);

/**
 * Connect to a storage server and stream a file's content word-by-word
 * to stdout with a small delay between words.
 */
void stream_file_from_storage(const char *filename, const char *ss_ip, int ss_port);

/**
 * Connect to a storage server, acquire a sentence lock, and run an
 * interactive write session where the user can insert words.
 */
void write_file_to_storage(const char *filename, int sentence_idx,
                           const char *ss_ip, int ss_port);

/**
 * Helper: send a filename-only request to a socket.
 * Used for READ, DELETE, UNDO, STREAM, INFO, EXEC, etc.
 */
void send_filename_request(int sock, msg_type_t type, const char *filename);

#endif /* DDS_CLIENT_NETWORK_H */
