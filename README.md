# Distributed Document System (DDS)

A high-performance, fault-tolerant distributed file system implemented in C, designed for collaborative document editing and reliable storage.

## Architecture

The system consists of three main components:
1. **Name Server (NS)**: Acts as the central directory and orchestrator. It manages the global file catalog, handles access control permissions, and coordinates fault tolerance mechanisms (heartbeats and replication).
2. **Storage Server (SS)**: Handles the physical storage of files. It supports concurrent atomic sentence-level editing using an in-memory linked-list document model, and provides features like streaming and checkpointing.
3. **Client**: An interactive REPL application that connects to the NS to discover files and connects directly to Storage Servers for read/write/stream operations.

## Features

- **Distributed File Catalog**: Fast O(1) lookups using a djb2 hash map backed by an LRU cache.
- **Concurrent Editing**: Multiple clients can edit different sentences of the same file simultaneously without conflicts.
- **Access Control**: Fine-grained read/write permissions per file, with an access request system.
- **Fault Tolerance**: Name Server actively monitors Storage Servers via heartbeats. Files are automatically replicated to backup servers and seamlessly recovered if a server crashes.
- **Checkpointing**: Create and revert to named file snapshots.
- **Streaming**: Stream large files word-by-word directly from storage.

## Building

Requires `gcc` and `make`.

```bash
make clean
make all
```

This will produce three executables in the `bin/` directory:
- `bin/name_server`
- `bin/storage_server`
- `bin/client_app`

## Usage

Start the Name Server (defaults to port 8080):
```bash
./bin/name_server
```

Start one or more Storage Servers (requires NS IP and a local port):
```bash
./bin/storage_server 127.0.0.1 8081
./bin/storage_server 127.0.0.1 8082
```

Start a Client:
```bash
./bin/client_app 127.0.0.1
```

## Client Commands

- `CREATE <file>`: Create a new file
- `READ <file>`: Read file content
- `WRITE <file> <sentence_idx>`: Edit a specific sentence
- `STREAM <file>`: Stream file word-by-word
- `VIEW [-a] [-l]`: List available files
- `INFO <file>`: View detailed metadata and permissions
- `CHECKPOINT <file> <tag>`: Save a file version
- `REVERT <file> <tag>`: Restore a file version

Type `HELP` in the client REPL for a full list of commands.
