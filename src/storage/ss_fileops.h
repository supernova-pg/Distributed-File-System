/**
 * @file ss_fileops.h
 * @brief File and directory operations for the Storage Server.
 */

#ifndef DDS_SS_FILEOPS_H
#define DDS_SS_FILEOPS_H

#include "protocol.h"
#include <sys/select.h>

/** Global path to the storage directory. */
extern char g_storage_path[512];

/**
 * Scan the storage directory recursively for files and populate the
 * provided array (up to max_count). Returns the number of files found.
 */
int ss_scan_directory(char files[][MAX_FILENAME_LEN], int max_count);

/** Create a new, empty file. */
void ss_file_create(const char *filename);

/** Send a complete file to a client socket (for CLI_READ). */
void ss_file_send(int client_sock, const char *filename);

/** Stream a file word-by-word to a client socket with small delays. */
void ss_file_stream(int client_sock, const char *filename);

/** Calculate file stats (size, words, chars) and send MSG_UPDATE_METADATA to NM. */
void ss_file_send_metadata(int nm_sock, const char *filename);

#endif /* DDS_SS_FILEOPS_H */
