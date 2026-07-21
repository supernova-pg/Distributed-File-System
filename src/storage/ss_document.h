/**
 * @file ss_document.h
 * @brief Linked-list document model for concurrent sentence editing.
 */

#ifndef DDS_SS_DOCUMENT_H
#define DDS_SS_DOCUMENT_H

#include "protocol.h"

/* ─────────── Document Data Structures ────────────────────────── */

/** A single word in a sentence. */
typedef struct word_node {
    char             *word;
    struct word_node *next;
} word_node_t;

/** A single sentence in a document. */
typedef struct sentence_node {
    word_node_t          *word_head;
    char                 delimiter; /* e.g., '.', '!', '?', '\n', or ' ' */
    struct sentence_node *next;
} sentence_node_t;

/** An active document loaded in memory for editing. */
typedef struct {
    int             active;
    char            filename[MAX_FILENAME_LEN];
    sentence_node_t *doc_head;
    int             users_editing;
    char            original_path[MAX_FILENAME_LEN * 2];
    char            backup_path[MAX_FILENAME_LEN * 2];
} active_doc_t;

extern active_doc_t g_active_docs[MAX_FILES_SYSTEM];

/* ─────────── Document Functions ──────────────────────────────── */

/** Initialize the active document pool. */
void doc_init_pool(void);

/** Find an active document by name, or -1 if not loaded. */
int doc_find_active(const char *filename);

/** Load a file from disk into the linked-list model. */
active_doc_t *doc_load_active(const char *filename, const char *storage_path);

/** Release an active document (free memory if users_editing == 0). */
void doc_release_active(active_doc_t *doc);

/** Flush a linked-list document back to disk. */
void doc_flush_to_disk(sentence_node_t *head, const char *filepath);

/** Parse a physical file into a linked-list document. */
sentence_node_t *doc_parse_file(const char *filepath);

/** Free a single sentence node and its words (not the whole chain). */
void doc_free_sentence_node(sentence_node_t *sent);

/** Free an entire document chain. */
void doc_free_chain(sentence_node_t *head);

/** Create a new word node. */
word_node_t *doc_create_word(const char *str);

/** Create a new sentence node. */
sentence_node_t *doc_create_sentence(char delim);

#endif /* DDS_SS_DOCUMENT_H */
