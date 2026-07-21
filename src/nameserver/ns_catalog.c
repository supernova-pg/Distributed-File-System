/**
 * @file ns_catalog.c
 * @brief File catalog, hash map (djb2), and LRU cache implementation.
 */

#include "common.h"
#include "ns_catalog.h"

/* ─────────── Global State Definitions ────────────────────────── */

client_info_t g_clients[MAX_CONNECTIONS];
ss_info_t     g_storage_servers[MAX_CONNECTIONS];
file_record_t g_file_catalog[MAX_FILES_SYSTEM];

/* ─────────── Hash Map (chained) ──────────────────────────────── */

typedef struct hash_node {
    char             key[MAX_FILENAME_LEN];
    int              slot;
    struct hash_node *next;
} hash_node_t;

static hash_node_t *hash_table[HASH_TABLE_SIZE];

/* djb2 hash function. */
static unsigned long hash_djb2(const char *str) {
    unsigned long h = 5381;
    int c;
    while ((c = *str++))
        h = ((h << 5) + h) + c;
    return h % HASH_TABLE_SIZE;
}

/* ─────────── LRU Cache ───────────────────────────────────────── */

typedef struct {
    int  valid;
    char key[MAX_FILENAME_LEN];
    int  slot;
} cache_entry_t;

static cache_entry_t lru_cache[LRU_CACHE_SIZE];

/* Promote a filename to the front of the LRU cache. */
static void cache_insert(const char *filename, int slot) {
    /* If already present, skip */
    for (int i = 0; i < LRU_CACHE_SIZE; i++) {
        if (lru_cache[i].valid && strcmp(lru_cache[i].key, filename) == 0)
            return;
    }
    /* Shift all entries right (evict the last one) */
    for (int i = LRU_CACHE_SIZE - 1; i > 0; i--)
        lru_cache[i] = lru_cache[i - 1];

    /* Insert at front */
    strncpy(lru_cache[0].key, filename, MAX_FILENAME_LEN);
    lru_cache[0].slot  = slot;
    lru_cache[0].valid = 1;
}

/* ──────────────── Public Functions ────────────────────────────── */

/* Initialize all catalog structures to empty state. */
void catalog_init(void) {
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        g_clients[i].active         = 0;
        g_storage_servers[i].active = 0;
    }
    for (int i = 0; i < MAX_FILES_SYSTEM; i++) {
        g_file_catalog[i].active       = 0;
        g_file_catalog[i].access_count = 0;
    }
    for (int i = 0; i < HASH_TABLE_SIZE; i++)
        hash_table[i] = NULL;
    for (int i = 0; i < LRU_CACHE_SIZE; i++)
        lru_cache[i].valid = 0;

    log_event("Catalog, hash map, and LRU cache initialized.");
}

/* Look up a file by name. Checks cache first, then hash map. */
int catalog_find(const char *filename) {
    /* 1. Check LRU cache */
    for (int i = 0; i < LRU_CACHE_SIZE; i++) {
        if (lru_cache[i].valid && strcmp(lru_cache[i].key, filename) == 0) {
            log_event("[CACHE HIT] '%s'", filename);
            return lru_cache[i].slot;
        }
    }

    /* 2. Check hash map */
    unsigned long idx = hash_djb2(filename);
    hash_node_t *node = hash_table[idx];
    while (node) {
        if (strcmp(node->key, filename) == 0) {
            log_event("[HASH HIT] '%s'", filename);
            cache_insert(filename, node->slot);
            return node->slot;
        }
        node = node->next;
    }

    log_event("[MISS] '%s' not found", filename);
    return -1;
}

/* Find the first empty catalog slot. */
int catalog_find_empty_slot(void) {
    for (int i = 0; i < MAX_FILES_SYSTEM; i++)
        if (!g_file_catalog[i].active)
            return i;
    return -1;
}

/* Insert a filename→slot entry into the hash map. */
void catalog_hash_insert(const char *filename, int slot) {
    unsigned long idx = hash_djb2(filename);
    hash_node_t *node = malloc(sizeof(hash_node_t));
    strncpy(node->key, filename, MAX_FILENAME_LEN);
    node->slot = slot;
    node->next = hash_table[idx];
    hash_table[idx] = node;
}

/* Remove a filename from the hash map. */
void catalog_hash_remove(const char *filename) {
    unsigned long idx = hash_djb2(filename);
    hash_node_t *cur = hash_table[idx], *prev = NULL;
    while (cur) {
        if (strcmp(cur->key, filename) == 0) {
            if (prev) prev->next = cur->next;
            else      hash_table[idx] = cur->next;
            free(cur);
            return;
        }
        prev = cur;
        cur  = cur->next;
    }
}

/* Invalidate a filename in the LRU cache. */
void catalog_cache_invalidate(const char *filename) {
    for (int i = 0; i < LRU_CACHE_SIZE; i++) {
        if (lru_cache[i].valid && strcmp(lru_cache[i].key, filename) == 0)
            lru_cache[i].valid = 0;
    }
}

/* Return the socket of any active storage server, or -1. */
int catalog_find_available_ss(void) {
    for (int i = 0; i < MAX_CONNECTIONS; i++)
        if (g_storage_servers[i].active)
            return i;
    return -1;
}
