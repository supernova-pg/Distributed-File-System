/**
 * @file ss_metadata.c
 * @brief Persistence of metadata (owners, permissions) on the Storage Server.
 */

#include "common.h"
#include "ss_metadata.h"
#include "ss_fileops.h"

/* Local cache of metadata */
typedef struct {
    int            active;
    char           filename[MAX_FILENAME_LEN];
    char           owner[MAX_USERNAME_LEN];
    access_entry_t access_list[MAX_ACCESS_ENTRIES];
    int            access_count;
} local_meta_t;

static local_meta_t g_local_meta[MAX_FILES_SYSTEM];

void ss_load_metadata(void) {
    for (int i = 0; i < MAX_FILES_SYSTEM; i++) g_local_meta[i].active = 0;

    char path[1024];
    snprintf(path, sizeof(path), "%s/.metadata", g_storage_path);
    FILE *f = fopen(path, "rb");
    if (!f) return;

    local_meta_t entry;
    while (fread(&entry, sizeof(entry), 1, f) == 1) {
        if (entry.active) {
            for (int i = 0; i < MAX_FILES_SYSTEM; i++) {
                if (!g_local_meta[i].active) {
                    g_local_meta[i] = entry;
                    break;
                }
            }
        }
    }
    fclose(f);
}

void ss_save_metadata(void) {
    char path[1024];
    snprintf(path, sizeof(path), "%s/.metadata", g_storage_path);
    FILE *f = fopen(path, "wb");
    if (!f) {
        perror("fopen .metadata");
        return;
    }

    for (int i = 0; i < MAX_FILES_SYSTEM; i++) {
        if (g_local_meta[i].active)
            fwrite(&g_local_meta[i], sizeof(local_meta_t), 1, f);
    }
    fclose(f);
}

void ss_update_file_metadata(const char *filename, const char *owner,
                             access_entry_t *access_list, int access_count) {
    int slot = -1;
    for (int i = 0; i < MAX_FILES_SYSTEM; i++) {
        if (g_local_meta[i].active && strcmp(g_local_meta[i].filename, filename) == 0) {
            slot = i; break;
        }
    }
    if (slot == -1) {
        for (int i = 0; i < MAX_FILES_SYSTEM; i++) {
            if (!g_local_meta[i].active) {
                slot = i; break;
            }
        }
    }
    if (slot == -1) return;

    g_local_meta[slot].active = 1;
    strncpy(g_local_meta[slot].filename, filename, MAX_FILENAME_LEN);
    strncpy(g_local_meta[slot].owner, owner, MAX_USERNAME_LEN);
    g_local_meta[slot].access_count = access_count;
    if (access_list && access_count > 0)
        memcpy(g_local_meta[slot].access_list, access_list,
               sizeof(access_entry_t) * access_count);
    else
        g_local_meta[slot].access_count = 0;

    ss_save_metadata();
}

int ss_get_file_metadata(const char *filename, char *owner_out,
                         access_entry_t *access_list_out, int *access_count_out) {
    for (int i = 0; i < MAX_FILES_SYSTEM; i++) {
        if (g_local_meta[i].active && strcmp(g_local_meta[i].filename, filename) == 0) {
            strncpy(owner_out, g_local_meta[i].owner, MAX_USERNAME_LEN);
            *access_count_out = g_local_meta[i].access_count;
            if (*access_count_out > 0 && access_list_out)
                memcpy(access_list_out, g_local_meta[i].access_list,
                       sizeof(access_entry_t) * (*access_count_out));
            return 1;
        }
    }
    /* Default */
    strcpy(owner_out, "unknown");
    *access_count_out = 0;
    return 0;
}

void ss_remove_file_metadata(const char *filename) {
    for (int i = 0; i < MAX_FILES_SYSTEM; i++) {
        if (g_local_meta[i].active && strcmp(g_local_meta[i].filename, filename) == 0) {
            g_local_meta[i].active = 0;
            ss_save_metadata();
            return;
        }
    }
}
