/**
 * @file ss_checkpoint.c
 * @brief Implementation of file checkpointing (snapshot) system.
 */

#include "common.h"
#include "ss_checkpoint.h"
#include "ss_fileops.h"
#include <sys/stat.h>
#include <dirent.h>

/* Helper to get the hidden .checkpoints directory path. */
static void get_cp_dir(char *path_out, size_t size) {
    snprintf(path_out, size, "%s/.checkpoints", g_storage_path);
}

void ss_checkpoint_init(void) {
    char path[1024];
    get_cp_dir(path, sizeof(path));
    struct stat st;
    if (stat(path, &st) == -1) {
        mkdir(path, 0755);
    }
}

static void copy_file(const char *src, const char *dst) {
    FILE *fs = fopen(src, "rb");
    FILE *fd = fopen(dst, "wb");
    if (!fs || !fd) {
        if (fs) fclose(fs);
        if (fd) fclose(fd);
        return;
    }
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), fs)) > 0)
        fwrite(buf, 1, n, fd);
    fclose(fs);
    fclose(fd);
}

void ss_checkpoint_create(int client_sock, const char *filename, const char *tag) {
    char src[1024], dst[1024], cp_dir[1024];
    get_cp_dir(cp_dir, sizeof(cp_dir));
    
    snprintf(src, sizeof(src), "%s/%s", g_storage_path, filename);
    snprintf(dst, sizeof(dst), "%s/%s_%s_%ld.cp",
             cp_dir, filename, tag, (long)time(NULL));

    struct stat st;
    if (stat(src, &st) == 0) {
        copy_file(src, dst);
        send_ok(client_sock);
    } else {
        send_header(client_sock, MSG_ERR_NOT_FOUND);
    }
}

void ss_checkpoint_view(int client_sock, const char *filename, const char *tag) {
    char cp_dir[1024];
    get_cp_dir(cp_dir, sizeof(cp_dir));

    char prefix[1024];
    snprintf(prefix, sizeof(prefix), "%s_%s_", filename, tag);

    DIR *dir = opendir(cp_dir);
    if (!dir) { send_header(client_sock, MSG_ERR_NOT_FOUND); return; }

    struct dirent *ent;
    char target_path[1024] = "";
    while ((ent = readdir(dir)) != NULL) {
        if (strncmp(ent->d_name, prefix, strlen(prefix)) == 0) {
            snprintf(target_path, sizeof(target_path), "%s/%s", cp_dir, ent->d_name);
            break;
        }
    }
    closedir(dir);

    if (strlen(target_path) == 0) {
        send_header(client_sock, MSG_ERR_NOT_FOUND);
        return;
    }

    FILE *f = fopen(target_path, "rb");
    if (!f) { send_header(client_sock, MSG_ERR); return; }

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    rewind(f);

    msg_header_t hdr;
    hdr.type         = MSG_SS_FILE_READY;
    hdr.payload_size = size;
    send(client_sock, &hdr, sizeof(hdr), 0);

    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        send(client_sock, buf, n, 0);

    fclose(f);
}

void ss_checkpoint_revert(int nm_sock, int client_sock, const char *filename,
                          const char *tag) {
    char cp_dir[1024];
    get_cp_dir(cp_dir, sizeof(cp_dir));

    char prefix[1024];
    snprintf(prefix, sizeof(prefix), "%s_%s_", filename, tag);

    DIR *dir = opendir(cp_dir);
    if (!dir) { send_header(client_sock, MSG_ERR_NOT_FOUND); return; }

    struct dirent *ent;
    char target_path[1024] = "";
    while ((ent = readdir(dir)) != NULL) {
        if (strncmp(ent->d_name, prefix, strlen(prefix)) == 0) {
            snprintf(target_path, sizeof(target_path), "%s/%s", cp_dir, ent->d_name);
            break;
        }
    }
    closedir(dir);

    if (strlen(target_path) == 0) {
        send_header(client_sock, MSG_ERR_NOT_FOUND);
        return;
    }

    char dst[1024];
    snprintf(dst, sizeof(dst), "%s/%s", g_storage_path, filename);
    copy_file(target_path, dst);

    ss_file_send_metadata(nm_sock, filename);
    send_ok(client_sock);
}

void ss_checkpoint_list(int client_sock, const char *filename) {
    char cp_dir[1024];
    get_cp_dir(cp_dir, sizeof(cp_dir));

    char prefix[1024];
    snprintf(prefix, sizeof(prefix), "%s_", filename);
    size_t plen = strlen(prefix);

    DIR *dir = opendir(cp_dir);
    if (!dir) { send_header(client_sock, MSG_ERR); return; }

    payload_checkpoint_item_t items[100];
    int count = 0;

    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL && count < 100) {
        if (strncmp(ent->d_name, prefix, plen) == 0) {
            char *tag_start = ent->d_name + plen;
            char *ts_start = strrchr(tag_start, '_');
            if (ts_start) {
                int tag_len = ts_start - tag_start;
                if (tag_len >= MAX_CHECKPOINT_TAG) tag_len = MAX_CHECKPOINT_TAG - 1;
                strncpy(items[count].tag, tag_start, tag_len);
                items[count].tag[tag_len] = '\0';
                
                items[count].created_at = (time_t)atol(ts_start + 1);
                count++;
            }
        }
    }
    closedir(dir);

    msg_header_t hdr;
    hdr.type         = MSG_CHECKPOINT_LIST_RESP;
    hdr.payload_size = sizeof(payload_checkpoint_list_hdr_t);

    payload_checkpoint_list_hdr_t ch = { count };
    send(client_sock, &hdr, sizeof(hdr), 0);
    send(client_sock, &ch, sizeof(ch), 0);

    for (int i = 0; i < count; i++)
        send(client_sock, &items[i], sizeof(items[i]), 0);
}
