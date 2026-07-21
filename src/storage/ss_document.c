/**
 * @file ss_document.c
 * @brief Linked-list document model implementation.
 */

#include "common.h"
#include "ss_document.h"
#include <ctype.h>

active_doc_t g_active_docs[MAX_FILES_SYSTEM];

/* ─────────── Node Allocators ─────────────────────────────────── */

word_node_t *doc_create_word(const char *str) {
    word_node_t *node = malloc(sizeof(word_node_t));
    node->word = strdup(str);
    node->next = NULL;
    return node;
}

sentence_node_t *doc_create_sentence(char delim) {
    sentence_node_t *node = malloc(sizeof(sentence_node_t));
    node->word_head = NULL;
    node->delimiter = delim;
    node->next      = NULL;
    return node;
}

void doc_free_sentence_node(sentence_node_t *sent) {
    if (!sent) return;
    word_node_t *curr = sent->word_head;
    while (curr) {
        word_node_t *nxt = curr->next;
        free(curr->word);
        free(curr);
        curr = nxt;
    }
    free(sent);
}

void doc_free_chain(sentence_node_t *head) {
    sentence_node_t *curr = head;
    while (curr) {
        sentence_node_t *nxt = curr->next;
        doc_free_sentence_node(curr);
        curr = nxt;
    }
}

/* ─────────── Parsing and Flushing ────────────────────────────── */

sentence_node_t *doc_parse_file(const char *filepath) {
    FILE *f = fopen(filepath, "r");
    if (!f) return NULL;

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    rewind(f);

    char *buf = malloc(size + 1);
    fread(buf, 1, size, f);
    buf[size] = '\0';
    fclose(f);

    sentence_node_t *doc_head = doc_create_sentence(' ');
    sentence_node_t *cur_sent = doc_head;
    word_node_t     *cur_word = NULL;

    char *wbuf = malloc(size + 1);
    int widx = 0;

    for (long i = 0; i < size; i++) {
        char c = buf[i];

        if (c == '.' || c == '!' || c == '?') {
            if (widx > 0) {
                wbuf[widx] = '\0';
                word_node_t *nw = doc_create_word(wbuf);
                if (!cur_word) cur_sent->word_head = nw;
                else           cur_word->next = nw;
                cur_word = nw;
                widx = 0;
            }
            cur_sent->delimiter = c;
            sentence_node_t *ns = doc_create_sentence(' ');
            cur_sent->next = ns;
            cur_sent = ns;
            cur_word = NULL;
        } else if (isspace(c)) {
            if (widx > 0) {
                wbuf[widx] = '\0';
                word_node_t *nw = doc_create_word(wbuf);
                if (!cur_word) cur_sent->word_head = nw;
                else           cur_word->next = nw;
                cur_word = nw;
                widx = 0;
            }
            if (c == '\n') {
                cur_sent->delimiter = '\n';
                sentence_node_t *ns = doc_create_sentence(' ');
                cur_sent->next = ns;
                cur_sent = ns;
                cur_word = NULL;
            }
        } else {
            wbuf[widx++] = c;
        }
    }

    if (widx > 0) {
        wbuf[widx] = '\0';
        word_node_t *nw = doc_create_word(wbuf);
        if (!cur_word) cur_sent->word_head = nw;
        else           cur_word->next = nw;
    }

    free(buf);
    free(wbuf);
    return doc_head;
}

void doc_flush_to_disk(sentence_node_t *head, const char *filepath) {
    FILE *f = fopen(filepath, "w");
    if (!f) return;

    sentence_node_t *cs = head;
    while (cs) {
        word_node_t *cw = cs->word_head;
        while (cw) {
            fprintf(f, "%s", cw->word);
            if (cw->next) fprintf(f, " ");
            cw = cw->next;
        }
        if (cs->delimiter == '\n') {
            fprintf(f, "\n");
        } else if (cs->delimiter != ' ' || cs->next != NULL) {
            fprintf(f, "%c ", cs->delimiter);
        }
        cs = cs->next;
    }
    fclose(f);
}

/* ─────────── Active Pool Management ──────────────────────────── */

void doc_init_pool(void) {
    for (int i = 0; i < MAX_FILES_SYSTEM; i++)
        g_active_docs[i].active = 0;
}

int doc_find_active(const char *filename) {
    for (int i = 0; i < MAX_FILES_SYSTEM; i++) {
        if (g_active_docs[i].active &&
            strcmp(g_active_docs[i].filename, filename) == 0)
            return i;
    }
    return -1;
}

active_doc_t *doc_load_active(const char *filename, const char *storage_path) {
    int idx = doc_find_active(filename);
    if (idx != -1) return &g_active_docs[idx];

    int slot = -1;
    for (int i = 0; i < MAX_FILES_SYSTEM; i++) {
        if (!g_active_docs[i].active) {
            slot = i;
            break;
        }
    }
    if (slot == -1) return NULL;

    active_doc_t *doc = &g_active_docs[slot];
    snprintf(doc->original_path, sizeof(doc->original_path), "%s/%s", storage_path, filename);
    snprintf(doc->backup_path, sizeof(doc->backup_path), "%s/%s.bak", storage_path, filename);

    doc->doc_head = doc_parse_file(doc->original_path);
    if (!doc->doc_head) return NULL;

    doc->active = 1;
    strncpy(doc->filename, filename, MAX_FILENAME_LEN);
    doc->users_editing = 0;

    return doc;
}

void doc_release_active(active_doc_t *doc) {
    if (!doc) return;
    doc->users_editing--;
    if (doc->users_editing <= 0) {
        doc_free_chain(doc->doc_head);
        doc->active = 0;
    }
}
