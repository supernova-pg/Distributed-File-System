# System Architecture

The Distributed Document System (DDS) relies on a custom multiplexed TCP protocol.

## 1. Top-Level Layout
- **include/protocol.h**: The single source of truth for all wire protocol structs, constants, and message types.
- **src/client/**: REPL and network routing logic.
- **src/nameserver/**: High-performance event loop (`ns_main.c`) delegating to a file catalog, permission subsystem, and fault tolerance monitor.
- **src/storage/**: The heavy-lifting IO layer. Translates physical files to an in-memory linked-list document model (`ss_document.c`) for atomic editing.

## 2. Message Flow

### 2.1 File Creation
1. Client sends `MSG_CREATE` (filename) to Name Server.
2. NS locates an empty catalog slot and finds an active Storage Server.
3. NS sends `MSG_SS_CREATE` to the chosen SS.
4. SS creates physical file and responds with `MSG_OK`.
5. NS relays success back to Client.

### 2.2 File Editing (Write Session)
1. Client sends `MSG_WRITE` (filename, sentence index) to NS.
2. NS verifies permissions and responds with `MSG_READ_LOCATION` (SS IP:Port).
3. Client opens a direct TCP connection to the SS, sending `MSG_CLIENT_WRITE`.
4. SS verifies no other client is locking that sentence index.
5. If free, SS grants lock. Client enters REPL edit mode.
6. Client sends `MSG_WRITE_UPDATE` for each word.
7. Client sends `MSG_WRITE_COMMIT`. SS flushes changes to disk and notifies NS to update metadata.

### 2.3 Fault Tolerance
- **Heartbeats**: NS pings all active SS instances every 5 seconds. If 3 heartbeats are missed, the SS is marked offline.
- **Replication**: When a file is created, NS assigns it to a backup SS. The primary SS metadata is replicated.
- **Failover**: If a primary SS dies, NS automatically routes client requests to the backup SS.
- **Recovery**: When a new SS registers, NS attempts to sync files from existing backups to the new SS to restore replication redundancy.
