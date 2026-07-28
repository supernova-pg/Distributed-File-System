/**
 * @file ss_metadata.h
 * @brief Metadata persistence for Storage Servers (e.g. owners and access lists).
 */

#ifndef DDS_SS_METADATA_H
#define DDS_SS_METADATA_H

#include "protocol.h"

/** Load local metadata from the .metadata file. */
void ss_load_metadata(void);

/** Save current local metadata to the .metadata file. */
void ss_save_metadata(void);

/** Update or add a file's metadata entry locally. */
void ss_update_file_metadata(const char *filename, const char *owner,
                             access_entry_t *access_list, int access_count);

/** Get a file's metadata from the local cache. Returns 1 on success. */
int ss_get_file_metadata(const char *filename, char *owner_out,
                         access_entry_t *access_list_out, int *access_count_out);

/** Remove a file's metadata locally. */
void ss_remove_file_metadata(const char *filename);

#endif /* DDS_SS_METADATA_H */
