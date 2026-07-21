/**
 * @file ns_fault.h
 * @brief Fault tolerance: heartbeat, replication, and recovery.
 */

#ifndef DDS_NS_FAULT_H
#define DDS_NS_FAULT_H

#include "ns_catalog.h"

/** Find a backup SS (different from the primary). Returns socket or -1. */
int find_backup_ss(int primary_sock);

/** Count how many storage servers are currently active. */
int count_active_ss(void);

/** Asynchronously replicate a file's metadata to a backup SS. */
void replicate_to_backup(int backup_sock, file_record_t *file);

/** Sync a single file from a backup SS to a recovering SS. */
void sync_file_to_recovering(int recovering_sock, int backup_sock,
                              const char *filename);

/** Sync all previously-owned files to a recovering SS. */
void sync_all_to_recovering(int recovering_sock);

/** Fetch file content from a storage server (NM acts as a client). */
char *fetch_file_from_ss(ss_info_t *ss, const char *filename);

#endif /* DDS_NS_FAULT_H */
