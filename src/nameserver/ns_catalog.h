/**
 * @file ns_catalog.h
 * @brief File catalog, hash map, and LRU cache for the Name Server.
 */

#ifndef DDS_NS_CATALOG_H
#define DDS_NS_CATALOG_H

#include "protocol.h"
#include <sys/select.h>

/* ─────────── Internal Data Types ─────────────────────────────── */

/** Information about a connected client. */
typedef struct {
    int  active;
    char username[MAX_USERNAME_LEN];
    char ip[MAX_IP_LEN];
} client_info_t;

/** Information about a registered Storage Server. */
typedef struct {
    int    active;
    char   ip[MAX_IP_LEN];
    int    client_port;
    char   peer_ip[MAX_IP_LEN];
    char   ss_id[MAX_USERNAME_LEN];
    time_t last_heartbeat;
    int    missed_heartbeats;
} ss_info_t;

/** Metadata for a single file in the system-wide catalog. */
typedef struct {
    int            active;
    char           filename[MAX_FILENAME_LEN];
    int            ss_sock;
    char           owner[MAX_USERNAME_LEN];
    access_entry_t access_list[MAX_ACCESS_ENTRIES];
    int            access_count;
    long           file_size;
    int            word_count;
    int            char_count;
    time_t         modified_at;
    time_t         accessed_at;
    int            backup_ss_sock;
} file_record_t;

/* ─────────── Global State (extern) ───────────────────────────── */

#define MAX_CONNECTIONS FD_SETSIZE
#define HASH_TABLE_SIZE 1024
#define LRU_CACHE_SIZE  5

extern client_info_t g_clients[MAX_CONNECTIONS];
extern ss_info_t     g_storage_servers[MAX_CONNECTIONS];
extern file_record_t g_file_catalog[MAX_FILES_SYSTEM];

/* ─────────── Catalog Functions ───────────────────────────────── */

/** Initialize all catalog, hash, and cache structures. */
void catalog_init(void);

/** Find a file's catalog index by name. Returns -1 if not found. */
int catalog_find(const char *filename);

/** Find the first empty slot in the catalog. Returns -1 if full. */
int catalog_find_empty_slot(void);

/** Add a filename→slot mapping to the hash map. */
void catalog_hash_insert(const char *filename, int slot);

/** Remove a filename from the hash map. */
void catalog_hash_remove(const char *filename);

/** Invalidate a filename in the LRU cache. */
void catalog_cache_invalidate(const char *filename);

/** Find the socket of any active storage server. Returns -1 if none. */
int catalog_find_available_ss(void);

#endif /* DDS_NS_CATALOG_H */
