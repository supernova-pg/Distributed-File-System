/**
 * @file protocol.h
 * @brief Wire protocol for the Distributed Document System.
 *
 * Defines all message types, payload structures, and constants shared
 * between the Client, Name Server, and Storage Server components.
 */

#ifndef DDS_PROTOCOL_H
#define DDS_PROTOCOL_H

#include <stdint.h>
#include <time.h>

/* ───────────────────────── Global Limits ───────────────────────── */

#define NAMESERVER_PORT      8080
#define MAX_USERNAME_LEN     50
#define MAX_IP_LEN           16
#define MAX_FILENAME_LEN     100
#define MAX_FILES_PER_SS     100
#define MAX_FILES_SYSTEM     1024
#define FILE_BUFFER_SIZE     4096
#define MAX_WORD_LEN         100
#define MAX_ACCESS_ENTRIES   50
#define MAX_CHECKPOINT_TAG   64

/* ───────────────────────── Permission Levels ───────────────────── */

/** Access levels that can be granted to a user on a file. */
typedef enum {
    PERM_NONE       = 0,
    PERM_READ       = 1,
    PERM_READ_WRITE = 2
} permission_t;

/* ───────────────────────── Message Types ───────────────────────── */

/**
 * Every network message begins with a `msg_header_t` whose `type` field
 * is one of these values.  They are grouped by feature area.
 */
typedef enum {
    /* Registration */
    MSG_CLIENT_REGISTER,
    MSG_SS_REGISTER,
    MSG_SS_FILE_ITEM,

    /* Generic responses */
    MSG_OK,
    MSG_ERR,

    /* File creation */
    MSG_CREATE,
    MSG_SS_CREATE,
    MSG_ERR_FILE_EXISTS,

    /* Read */
    MSG_READ,
    MSG_READ_LOCATION,
    MSG_CLIENT_READ,
    MSG_ERR_NOT_FOUND,
    MSG_SS_FILE_READY,

    /* Write */
    MSG_WRITE,
    MSG_CLIENT_WRITE,
    MSG_OK_LOCKED,
    MSG_ERR_LOCKED,
    MSG_WRITE_UPDATE,
    MSG_WRITE_COMMIT,
    MSG_ERR_BAD_SENTENCE,
    MSG_ERR_BAD_WORD,

    /* User listing */
    MSG_LIST_USERS,
    MSG_LIST_USERS_HDR,
    MSG_LIST_USERS_ITEM,

    /* Delete / Undo */
    MSG_DELETE,
    MSG_SS_DELETE,
    MSG_UNDO,
    MSG_SS_UNDO,

    /* Streaming */
    MSG_STREAM,
    MSG_CLIENT_STREAM,

    /* Access errors */
    MSG_ERR_ACCESS_DENIED,

    /* Metadata */
    MSG_UPDATE_METADATA,
    MSG_VIEW_FILES,
    MSG_VIEW_FILES_HDR,
    MSG_VIEW_ITEM_SHORT,
    MSG_VIEW_ITEM_LONG,
    MSG_FILE_INFO,
    MSG_FILE_INFO_RESP,

    /* Access control */
    MSG_GRANT_ACCESS,
    MSG_REVOKE_ACCESS,
    MSG_SS_GRANT_ACCESS,
    MSG_SS_REVOKE_ACCESS,

    /* Remote execution */
    MSG_EXEC,
    MSG_EXEC_OUTPUT,
    MSG_EXEC_DONE,

    /* Folder operations */
    MSG_CREATE_FOLDER,
    MSG_SS_CREATE_FOLDER,
    MSG_MOVE_FILE,
    MSG_SS_MOVE_FILE,
    MSG_VIEW_FOLDER,
    MSG_SS_CHECK_FOLDER,

    /* Checkpoints */
    MSG_CHECKPOINT_CREATE,
    MSG_SS_CHECKPOINT_CREATE,
    MSG_CHECKPOINT_VIEW,
    MSG_SS_CHECKPOINT_VIEW,
    MSG_CHECKPOINT_REVERT,
    MSG_SS_CHECKPOINT_REVERT,
    MSG_CHECKPOINT_LIST,
    MSG_SS_CHECKPOINT_LIST,
    MSG_CHECKPOINT_LIST_RESP,

    /* Access requests */
    MSG_REQUEST_ACCESS,
    MSG_CHECK_REQUESTS,
    MSG_REQUEST_LIST_RESP,
    MSG_APPROVE_REQUEST,
    MSG_DENY_REQUEST,

    /* Fault tolerance */
    MSG_REPLICATE_FILE,
    MSG_SS_HEARTBEAT,
    MSG_SS_HEARTBEAT_RESP,
    MSG_SYNC_FROM_BACKUP,
    MSG_GET_FILE_CONTENT
} msg_type_t;

/* ──────────────────────── Message Header ──────────────────────── */

/** Fixed-size header sent before every payload. */
typedef struct {
    msg_type_t type;
    int        payload_size;
} msg_header_t;

/* ───────────────────── Payload Structures ─────────────────────── */

/** A single entry in a file's access control list. */
typedef struct {
    char         username[MAX_USERNAME_LEN];
    permission_t level;
} access_entry_t;

/** Client → NS: register with a username. */
typedef struct {
    char username[MAX_USERNAME_LEN];
} payload_client_register_t;

/** SS → NS: register and declare how many files it has. */
typedef struct {
    char ss_ip[MAX_IP_LEN];
    int  client_port;
    int  file_count;
} payload_ss_register_t;

/** SS → NS: one file item during registration. */
typedef struct {
    char           filename[MAX_FILENAME_LEN];
    char           owner[MAX_USERNAME_LEN];
    int            access_count;
    access_entry_t access_list[MAX_ACCESS_ENTRIES];
} payload_file_item_t;

/** Client → NS: a request that carries only a filename. */
typedef struct {
    char filename[MAX_FILENAME_LEN];
} payload_filename_t;

/** NS → SS: create a file with an owner. */
typedef struct {
    char filename[MAX_FILENAME_LEN];
    char owner[MAX_USERNAME_LEN];
} payload_ss_create_t;

/** NS → Client: location of a storage server for read/write/stream. */
typedef struct {
    char ss_ip[MAX_IP_LEN];
    int  ss_port;
} payload_location_t;

/** Client → SS: request to write at a specific sentence index. */
typedef struct {
    char filename[MAX_FILENAME_LEN];
    int  sentence_index;
} payload_client_write_t;

/** Client → SS: insert content at a word index during a write session. */
typedef struct {
    int  word_index;
    char content[MAX_WORD_LEN];
} payload_write_update_t;

/** NS → Client: header for a user list response. */
typedef struct {
    int user_count;
} payload_user_list_hdr_t;

/** NS → Client: one user in the user list. */
typedef struct {
    char username[MAX_USERNAME_LEN];
} payload_user_list_item_t;

/** SS → NS: updated file statistics after a write or create. */
typedef struct {
    char   filename[MAX_FILENAME_LEN];
    long   file_size;
    int    word_count;
    int    char_count;
    time_t modified_at;
    time_t accessed_at;
} payload_metadata_update_t;

/** Client → NS: flags for the VIEW command. */
typedef struct {
    int show_all;
    int long_format;
} payload_view_request_t;

/** NS → Client: header for a view response. */
typedef struct {
    int file_count;
} payload_view_header_t;

/** NS → Client: short view item (filename only). */
typedef struct {
    char filename[MAX_FILENAME_LEN];
} payload_view_item_short_t;

/** NS → Client: full metadata for a file (long view / info). */
typedef struct {
    char   filename[MAX_FILENAME_LEN];
    char   owner[MAX_USERNAME_LEN];
    long   file_size;
    int    word_count;
    int    char_count;
    time_t modified_at;
    time_t accessed_at;
    int    access_count;
} payload_file_metadata_t;

/** Client → NS: grant or revoke access for a user on a file. */
typedef struct {
    char         filename[MAX_FILENAME_LEN];
    char         username[MAX_USERNAME_LEN];
    permission_t level;
} payload_access_change_t;

/** NS → Client: one line of exec output. */
typedef struct {
    char line[FILE_BUFFER_SIZE];
} payload_exec_output_t;

/** Client → NS: create or view a folder. */
typedef struct {
    char folder_name[MAX_FILENAME_LEN];
} payload_folder_t;

/** Client → NS: move a file into a folder. */
typedef struct {
    char filename[MAX_FILENAME_LEN];
    char folder_name[MAX_FILENAME_LEN];
} payload_move_file_t;

/** Client → NS: create/view/revert a checkpoint. */
typedef struct {
    char filename[MAX_FILENAME_LEN];
    char tag[MAX_CHECKPOINT_TAG];
} payload_checkpoint_t;

/** Client → NS: list checkpoints for a file. */
typedef struct {
    char filename[MAX_FILENAME_LEN];
} payload_checkpoint_list_req_t;

/** NS → Client: header for checkpoint list. */
typedef struct {
    int count;
} payload_checkpoint_list_hdr_t;

/** NS → Client: one checkpoint entry. */
typedef struct {
    char   tag[MAX_CHECKPOINT_TAG];
    time_t created_at;
} payload_checkpoint_item_t;

/** Client → NS: request access to a file from its owner. */
typedef struct {
    char         filename[MAX_FILENAME_LEN];
    char         requester[MAX_USERNAME_LEN];
    permission_t requested_level;
} payload_access_request_t;

/** NS → Client: header for pending access requests. */
typedef struct {
    int count;
} payload_request_list_hdr_t;

/** NS → Client: one pending access request. */
typedef struct {
    int          request_id;
    char         filename[MAX_FILENAME_LEN];
    char         requester[MAX_USERNAME_LEN];
    permission_t requested_level;
    time_t       created_at;
} payload_request_item_t;

/** Client → NS: approve or deny a request by ID. */
typedef struct {
    int request_id;
} payload_request_decision_t;

/** NS → SS: replicate a file to a backup storage server. */
typedef struct {
    char           filename[MAX_FILENAME_LEN];
    char           owner[MAX_USERNAME_LEN];
    int            access_count;
    access_entry_t access_list[MAX_ACCESS_ENTRIES];
    long           file_size;
} payload_replicate_t;

/** SS → NS: heartbeat identification. */
typedef struct {
    char ss_id[MAX_USERNAME_LEN];
} payload_heartbeat_t;

/** NS → SS: sync a specific file from backup. */
typedef struct {
    char filename[MAX_FILENAME_LEN];
} payload_sync_file_t;

#endif /* DDS_PROTOCOL_H */
