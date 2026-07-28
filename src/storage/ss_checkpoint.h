/**
 * @file ss_checkpoint.h
 * @brief Checkpoint creation and version history management.
 */

#ifndef DDS_SS_CHECKPOINT_H
#define DDS_SS_CHECKPOINT_H

#include "protocol.h"

/** Initialize checkpoint directory. */
void ss_checkpoint_init(void);

/** Create a checkpoint of a file. */
void ss_checkpoint_create(int client_sock, const char *filename, const char *tag);

/** Send a checkpoint's content to a client socket. */
void ss_checkpoint_view(int client_sock, const char *filename, const char *tag);

/** Revert a file to a specific checkpoint. */
void ss_checkpoint_revert(int nm_sock, int client_sock, const char *filename,
                          const char *tag);

/** Send a list of all checkpoints for a file. */
void ss_checkpoint_list(int client_sock, const char *filename);

#endif /* DDS_SS_CHECKPOINT_H */
