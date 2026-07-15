/**
 * @file client_main.c
 * @brief Entry point for the DDS client application.
 *
 * Connects to the Name Server, registers the user, and runs an
 * interactive REPL that dispatches to command handlers.
 */

#include "common.h"
#include "client_commands.h"
#include "client_network.h"
#include <netinet/in.h>

/* Print usage information for all available commands. */
static void print_help(void) {
    printf("\n=== Distributed Document System — Commands ===\n");
    printf("  CREATE <file>                   Create a new file\n");
    printf("  READ <file>                     Read a file\n");
    printf("  WRITE <file> <sentence_idx>     Edit a sentence\n");
    printf("  STREAM <file>                   Stream a file word-by-word\n");
    printf("  DELETE <file>                   Delete a file (owner only)\n");
    printf("  UNDO <file>                     Undo last write\n");
    printf("  VIEW [-a] [-l]                  List files\n");
    printf("  INFO <file>                     Show file metadata\n");
    printf("  LIST                            List connected users\n");
    printf("  ADDACCESS -R|-W <file> <user>   Grant access\n");
    printf("  REMACCESS <file> <user>         Revoke access\n");
    printf("  REQACCESS -R|-W <file>          Request access from owner\n");
    printf("  CHECKREQUESTS                   Review pending requests\n");
    printf("  EXEC <file>                     Execute a script\n");
    printf("  CREATEFOLDER <dir>              Create a folder\n");
    printf("  MOVE <file> <dir>               Move file to folder\n");
    printf("  VIEWFOLDER <dir>                List folder contents\n");
    printf("  CHECKPOINT <file> <tag>         Save a checkpoint\n");
    printf("  VIEWCHECKPOINT <file> <tag>     View checkpoint content\n");
    printf("  REVERT <file> <tag>             Revert to checkpoint\n");
    printf("  LISTCHECKPOINTS <file>          List checkpoints\n");
    printf("  HELP                            Show this message\n");
    printf("  EXIT                            Quit\n");
    printf("================================================\n\n");
}

int main(int argc, char *argv[]) {
    /* Resolve Name Server IP (default: localhost) */
    char ns_ip[MAX_IP_LEN] = "127.0.0.1";
    if (argc >= 2) strncpy(ns_ip, argv[1], sizeof(ns_ip) - 1);

    /* Get username from the user */
    char username[MAX_USERNAME_LEN];
    printf("Enter your username: ");
    fgets(username, MAX_USERNAME_LEN, stdin);
    username[strcspn(username, "\n")] = 0;

    /* Connect to the Name Server */
    int ns_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (ns_sock < 0) fatal_error("socket");

    struct sockaddr_in ns_addr;
    memset(&ns_addr, 0, sizeof(ns_addr));
    ns_addr.sin_family = AF_INET;
    ns_addr.sin_port   = htons(NAMESERVER_PORT);
    if (inet_pton(AF_INET, ns_ip, &ns_addr.sin_addr) <= 0)
        fatal_error("inet_pton");
    if (connect(ns_sock, (struct sockaddr *)&ns_addr, sizeof(ns_addr)) < 0)
        fatal_error("connect to name server");

    printf("Connected to Name Server at %s.\n", ns_ip);

    /* Register with the Name Server */
    msg_header_t hdr;
    hdr.type         = MSG_CLIENT_REGISTER;
    hdr.payload_size = sizeof(payload_client_register_t);
    payload_client_register_t reg;
    strncpy(reg.username, username, MAX_USERNAME_LEN);
    if (send(ns_sock, &hdr, sizeof(hdr), 0) < 0) fatal_error("send reg hdr");
    if (send(ns_sock, &reg, sizeof(reg), 0) < 0) fatal_error("send reg");
    if (recv(ns_sock, &hdr, sizeof(hdr), 0) < 0 || hdr.type != MSG_OK)
        fatal_error("registration rejected");

    printf("Welcome, %s!\n", username);
    print_help();

    /* ───────────── Interactive REPL ─────────────────────────── */
    char line[1024];
    while (1) {
        printf("> ");
        fflush(stdout);
        if (fgets(line, sizeof(line), stdin) == NULL) break;

        char *cmd = strtok(line, " \n");
        if (cmd == NULL) continue;

        if (strcmp(cmd, "EXIT") == 0 || strcmp(cmd, "exit") == 0) {
            break;
        }
        else if (strcmp(cmd, "HELP") == 0 || strcmp(cmd, "help") == 0) {
            print_help();
        }
        else if (strcmp(cmd, "CREATE") == 0) {
            char *f = strtok(NULL, " \n");
            if (!f) printf("Usage: CREATE <filename>\n");
            else    cmd_create(ns_sock, f);
        }
        else if (strcmp(cmd, "READ") == 0) {
            char *f = strtok(NULL, " \n");
            if (!f) printf("Usage: READ <filename>\n");
            else    cmd_read(ns_sock, f);
        }
        else if (strcmp(cmd, "WRITE") == 0) {
            char *f = strtok(NULL, " \n");
            char *s = strtok(NULL, " \n");
            if (!f || !s) printf("Usage: WRITE <filename> <sentence_index>\n");
            else          cmd_write(ns_sock, f, atoi(s));
        }
        else if (strcmp(cmd, "LIST") == 0) {
            cmd_list_users(ns_sock);
        }
        else if (strcmp(cmd, "DELETE") == 0) {
            char *f = strtok(NULL, " \n");
            if (!f) printf("Usage: DELETE <filename>\n");
            else    cmd_delete(ns_sock, f);
        }
        else if (strcmp(cmd, "UNDO") == 0) {
            char *f = strtok(NULL, " \n");
            if (!f) printf("Usage: UNDO <filename>\n");
            else    cmd_undo(ns_sock, f);
        }
        else if (strcmp(cmd, "STREAM") == 0) {
            char *f = strtok(NULL, " \n");
            if (!f) printf("Usage: STREAM <filename>\n");
            else    cmd_stream(ns_sock, f);
        }
        else if (strcmp(cmd, "VIEW") == 0) {
            char *flags = strtok(NULL, " \n");
            cmd_view(ns_sock, flags);
        }
        else if (strcmp(cmd, "INFO") == 0) {
            char *f = strtok(NULL, " \n");
            if (!f) printf("Usage: INFO <filename>\n");
            else    cmd_info(ns_sock, f);
        }
        else if (strcmp(cmd, "ADDACCESS") == 0) {
            char *flag = strtok(NULL, " \n");
            char *file = strtok(NULL, " \n");
            char *user = strtok(NULL, "\n");
            if (!flag || !file || !user) {
                printf("Usage: ADDACCESS -R|-W <filename> <username>\n");
            } else {
                /* Trim whitespace from username */
                while (*user == ' ') user++;
                size_t len = strlen(user);
                while (len > 0 && user[len - 1] == ' ') user[--len] = '\0';
                cmd_add_access(ns_sock, flag, file, user);
            }
        }
        else if (strcmp(cmd, "REMACCESS") == 0) {
            char *file = strtok(NULL, " \n");
            char *user = strtok(NULL, "\n");
            if (!file || !user) {
                printf("Usage: REMACCESS <filename> <username>\n");
            } else {
                while (*user == ' ') user++;
                size_t len = strlen(user);
                while (len > 0 && user[len - 1] == ' ') user[--len] = '\0';
                cmd_remove_access(ns_sock, file, user);
            }
        }
        else if (strcmp(cmd, "REQACCESS") == 0) {
            char *flag = strtok(NULL, " \n");
            char *file = strtok(NULL, " \n");
            if (!flag || !file) printf("Usage: REQACCESS -R|-W <filename>\n");
            else cmd_request_access(ns_sock, flag, file, username);
        }
        else if (strcmp(cmd, "CHECKREQUESTS") == 0) {
            cmd_check_requests(ns_sock);
        }
        else if (strcmp(cmd, "EXEC") == 0) {
            char *f = strtok(NULL, " \n");
            if (!f) printf("Usage: EXEC <filename>\n");
            else    cmd_exec(ns_sock, f);
        }
        else if (strcmp(cmd, "CREATEFOLDER") == 0) {
            char *d = strtok(NULL, " \n");
            if (!d) printf("Usage: CREATEFOLDER <dirname>\n");
            else    cmd_create_folder(ns_sock, d);
        }
        else if (strcmp(cmd, "MOVE") == 0) {
            char *f = strtok(NULL, " \n");
            char *d = strtok(NULL, " \n");
            if (!f || !d) printf("Usage: MOVE <filename> <dirname>\n");
            else          cmd_move_file(ns_sock, f, d);
        }
        else if (strcmp(cmd, "VIEWFOLDER") == 0) {
            char *d = strtok(NULL, " \n");
            if (!d) printf("Usage: VIEWFOLDER <dirname>\n");
            else    cmd_view_folder(ns_sock, d);
        }
        else if (strcmp(cmd, "CHECKPOINT") == 0) {
            char *f = strtok(NULL, " \n");
            char *t = strtok(NULL, " \n");
            if (!f || !t) printf("Usage: CHECKPOINT <filename> <tag>\n");
            else          cmd_checkpoint(ns_sock, f, t);
        }
        else if (strcmp(cmd, "VIEWCHECKPOINT") == 0) {
            char *f = strtok(NULL, " \n");
            char *t = strtok(NULL, " \n");
            if (!f || !t) printf("Usage: VIEWCHECKPOINT <filename> <tag>\n");
            else          cmd_view_checkpoint(ns_sock, f, t);
        }
        else if (strcmp(cmd, "REVERT") == 0) {
            char *f = strtok(NULL, " \n");
            char *t = strtok(NULL, " \n");
            if (!f || !t) printf("Usage: REVERT <filename> <tag>\n");
            else          cmd_revert(ns_sock, f, t);
        }
        else if (strcmp(cmd, "LISTCHECKPOINTS") == 0) {
            char *f = strtok(NULL, " \n");
            if (!f) printf("Usage: LISTCHECKPOINTS <filename>\n");
            else    cmd_list_checkpoints(ns_sock, f);
        }
        else {
            printf("Unknown command '%s'. Type HELP for a list of commands.\n", cmd);
        }
    }

    close(ns_sock);
    printf("Goodbye.\n");
    return 0;
}
