/**
 * @file ss_fileops.c
 * @brief File read, stream, create, and directory scan operations.
 */

#include "common.h"
#include "ss_fileops.h"
#include <dirent.h>
#include <sys/stat.h>

char g_storage_path[512] = "./files";

/* ─────────── Directory Scanning ──────────────────────────────── */

/* Recursively scan directory (helper). */
static void scan_dir_recursive(const char *base, const char *rel,
                               char files[][MAX_FILENAME_LEN],
                               int *count, int max_count) {
    if (*count >= max_count) return;
    
    char path[1024];
    if (rel[0] == '\0') snprintf(path, sizeof(path), "%s", base);
    else                snprintf(path, sizeof(path), "%s/%s", base, rel);

    DIR *dir = opendir(path);
    if (!dir) return;

    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL) {
        if (*count >= max_count) break;
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) continue;

        char sub_rel[1024];
        if (rel[0] == '\0') snprintf(sub_rel, sizeof(sub_rel), "%s", ent->d_name);
        else                snprintf(sub_rel, sizeof(sub_rel), "%s/%s", rel, ent->d_name);

        char full_path[1024];
        snprintf(full_path, sizeof(full_path), "%s/%s", base, sub_rel);

        struct stat st;
        if (stat(full_path, &st) == 0) {
            if (S_ISDIR(st.st_mode)) {
                /* Skip hidden folders like .checkpoints and .metadata */
                if (ent->d_name[0] != '.')
                    scan_dir_recursive(base, sub_rel, files, count, max_count);
            } else if (S_ISREG(st.st_mode)) {
                /* Skip hidden files and backups */
                if (ent->d_name[0] != '.' && !strstr(ent->d_name, ".bak")) {
                    strncpy(files[*count], sub_rel, MAX_FILENAME_LEN);
                    (*count)++;
                }
            }
        }
    }
    closedir(dir);
}

int ss_scan_directory(char files[][MAX_FILENAME_LEN], int max_count) {
    int count = 0;
    scan_dir_recursive(g_storage_path, "", files, &count, max_count);
    return count;
}

/* ─────────── File Creation & Updates ─────────────────────────── */

void ss_file_create(const char *filename) {
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", g_storage_path, filename);
    FILE *f = fopen(path, "w");
    if (f) fclose(f);
}

void ss_file_send_metadata(int nm_sock, const char *filename) {
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", g_storage_path, filename);

    FILE *f = fopen(path, "r");
    if (!f) return;

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    rewind(f);

    int words = 0, chars = 0, in_word = 0;
    int c;
    while ((c = fgetc(f)) != EOF) {
        chars++;
        if (c == ' ' || c == '\n' || c == '\t') {
            in_word = 0;
        } else if (!in_word) {
            in_word = 1;
            words++;
        }
    }
    fclose(f);

    msg_header_t hdr;
    hdr.type         = MSG_UPDATE_METADATA;
    hdr.payload_size = sizeof(payload_metadata_update_t);

    payload_metadata_update_t req;
    strncpy(req.filename, filename, MAX_FILENAME_LEN);
    req.file_size   = size;
    req.word_count  = words;
    req.char_count  = chars;
    req.modified_at = time(NULL);
    req.accessed_at = time(NULL);

    send(nm_sock, &hdr, sizeof(hdr), 0);
    send(nm_sock, &req, sizeof(req), 0);
}

/* ─────────── Client File Access ──────────────────────────────── */

void ss_file_send(int client_sock, const char *filename) {
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", g_storage_path, filename);

    FILE *f = fopen(path, "r");
    if (!f) {
        send_header(client_sock, MSG_ERR_NOT_FOUND);
        return;
    }

    send_header(client_sock, MSG_SS_FILE_READY);

    char buf[FILE_BUFFER_SIZE];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        send(client_sock, buf, n, 0);

    fclose(f);
}

void ss_file_stream(int client_sock, const char *filename) {
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", g_storage_path, filename);

    FILE *f = fopen(path, "r");
    if (!f) {
        send_header(client_sock, MSG_ERR_NOT_FOUND);
        return;
    }

    send_header(client_sock, MSG_SS_FILE_READY);

    char word[256];
    while (fscanf(f, "%255s", word) == 1) {
        /* Append space */
        char chunk[257];
        snprintf(chunk, sizeof(chunk), "%s ", word);
        if (send(client_sock, chunk, strlen(chunk), 0) < 0) break;
        
        /* 50ms delay per word */
        struct timespec req = {0, 50000000L};
        nanosleep(&req, NULL);
    }

    fclose(f);
}
