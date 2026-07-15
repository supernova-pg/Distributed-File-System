/**
 * @file client_commands.h
 * @brief Declarations for each client command handler.
 *
 * Every function here corresponds to one user-facing command in the
 * interactive REPL (e.g. CREATE, READ, WRITE, LIST ...).
 */

#ifndef DDS_CLIENT_COMMANDS_H
#define DDS_CLIENT_COMMANDS_H

/** Handle the CREATE <filename> command. */
void cmd_create(int ns_sock, const char *filename);

/** Handle the READ <filename> command. */
void cmd_read(int ns_sock, const char *filename);

/** Handle the WRITE <filename> <sentence_index> command. */
void cmd_write(int ns_sock, const char *filename, int sentence_idx);

/** Handle the LIST command (show connected users). */
void cmd_list_users(int ns_sock);

/** Handle the DELETE <filename> command. */
void cmd_delete(int ns_sock, const char *filename);

/** Handle the UNDO <filename> command. */
void cmd_undo(int ns_sock, const char *filename);

/** Handle the STREAM <filename> command. */
void cmd_stream(int ns_sock, const char *filename);

/** Handle the VIEW [-a] [-l] command. */
void cmd_view(int ns_sock, const char *flags);

/** Handle the INFO <filename> command. */
void cmd_info(int ns_sock, const char *filename);

/** Handle the ADDACCESS -R|-W <filename> <username> command. */
void cmd_add_access(int ns_sock, const char *flag, const char *filename,
                    const char *target_user);

/** Handle the REMACCESS <filename> <username> command. */
void cmd_remove_access(int ns_sock, const char *filename,
                       const char *target_user);

/** Handle the REQACCESS -R|-W <filename> command. */
void cmd_request_access(int ns_sock, const char *flag, const char *filename,
                        const char *current_user);

/** Handle the CHECKREQUESTS command. */
void cmd_check_requests(int ns_sock);

/** Handle the EXEC <filename> command. */
void cmd_exec(int ns_sock, const char *filename);

/** Handle the CREATEFOLDER <dirname> command. */
void cmd_create_folder(int ns_sock, const char *dirname);

/** Handle the MOVE <filename> <dirname> command. */
void cmd_move_file(int ns_sock, const char *filename, const char *dirname);

/** Handle the VIEWFOLDER <dirname> command. */
void cmd_view_folder(int ns_sock, const char *dirname);

/** Handle the CHECKPOINT <filename> <tag> command. */
void cmd_checkpoint(int ns_sock, const char *filename, const char *tag);

/** Handle the VIEWCHECKPOINT <filename> <tag> command. */
void cmd_view_checkpoint(int ns_sock, const char *filename, const char *tag);

/** Handle the REVERT <filename> <tag> command. */
void cmd_revert(int ns_sock, const char *filename, const char *tag);

/** Handle the LISTCHECKPOINTS <filename> command. */
void cmd_list_checkpoints(int ns_sock, const char *filename);

#endif /* DDS_CLIENT_COMMANDS_H */
