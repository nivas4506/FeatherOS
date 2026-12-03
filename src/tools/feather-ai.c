/*
 * feather-ai - FeatherOS System AI CLI Client (Milestone 3 & 4)
 *
 * Connects to featherd via /run/feather/ai.sock using streaming JSON-RPC.
 * Usage:
 *   feather-ai status
 *   feather-ai ask "<natural language query>"
 *   feather-ai run "<natural language task>" [--yes]
 *   feather-ai diagnose
 *   feather-ai inspect ["<question>"]
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_PATH "/run/feather/ai.sock"
#define BUF_SIZE    8192

static void json_escape(const char *src, char *dst, size_t dst_sz) {
    size_t j = 0;
    for (size_t i = 0; src[i] && j + 6 < dst_sz; i++) {
        unsigned char c = (unsigned char)src[i];
        if (c == '"' || c == '\\') {
            dst[j++] = '\\';
            dst[j++] = (char)c;
        } else if (c == '\n') {
            dst[j++] = '\\';
            dst[j++] = 'n';
        } else if (c >= 0x20) {
            dst[j++] = (char)c;
        }
    }
    dst[j] = '\0';
}

static int parse_token_line(const char *line, char *out, size_t out_sz) {
    const char *p = strstr(line, "\"token\":\"");
    if (!p) return 0;
    p += 9;
    size_t i = 0;
    while (*p && *p != '"' && i + 1 < out_sz) {
        if (*p == '\\' && *(p + 1)) {
            p++;
            if (*p == 'n') out[i++] = '\n';
            else if (*p == 't') out[i++] = '\t';
            else if (*p == 'r') out[i++] = '\r';
            else out[i++] = *p;
        } else {
            out[i++] = *p;
        }
        p++;
    }
    out[i] = '\0';
    return 1;
}

static int query_daemon(const char *json_req, char *accum, size_t accum_sz, int print_stream) {
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        perror("feather-ai: socket");
        return 1;
    }

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", SOCKET_PATH);

    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        fprintf(stderr, "feather-ai: cannot connect to %s (is featherd running?)\n", SOCKET_PATH);
        close(fd);
        return 1;
    }

    (void)write(fd, json_req, strlen(json_req));
    shutdown(fd, SHUT_WR);

    FILE *fp = fdopen(fd, "r");
    if (!fp) {
        close(fd);
        return 1;
    }

    if (accum && accum_sz > 0) accum[0] = '\0';
    size_t accum_len = 0;

    char line[BUF_SIZE];
    char tok[BUF_SIZE];
    while (fgets(line, sizeof(line), fp)) {
        if (parse_token_line(line, tok, sizeof(tok))) {
            if (print_stream) {
                fputs(tok, stdout);
                fflush(stdout);
            }
            if (accum && accum_sz > 0) {
                size_t tlen = strlen(tok);
                if (accum_len + tlen + 1 < accum_sz) {
                    memcpy(accum + accum_len, tok, tlen);
                    accum_len += tlen;
                    accum[accum_len] = '\0';
                }
            }
        }
    }
    if (print_stream) {
        fputc('\n', stdout);
    }

    fclose(fp);
    return 0;
}

static void usage(void) {
    printf("FeatherOS System AI CLI (feather-ai)\n"
           "Usage:\n"
           "  feather-ai status                 Show featherd & memory status\n"
           "  feather-ai ask \"<query>\"          Ask AI or translate to a shell command\n"
           "  feather-ai run \"<task>\" [--yes]   Propose & execute a command with confirmation\n"
           "  feather-ai diagnose               Analyze kernel/GPU/memory health\n"
           "  feather-ai inspect [\"<query>\"]    Capture display buffer & run VLM inspection\n"
           "  feather-ai reset                  Clear rolling conversation memory\n");
}

int main(int argc, char **argv) {
    if (argc < 2) {
        usage();
        return 0;
    }

    const char *sub = argv[1];
    char req[BUF_SIZE];
    char esc[2048];

    if (strcmp(sub, "status") == 0) {
        snprintf(req, sizeof(req), "{\"action\":\"status\"}\n");
        return query_daemon(req, NULL, 0, 1);
    }

    if (strcmp(sub, "diagnose") == 0) {
        snprintf(req, sizeof(req), "{\"action\":\"diagnose\"}\n");
        return query_daemon(req, NULL, 0, 1);
    }

    if (strcmp(sub, "reset") == 0) {
        snprintf(req, sizeof(req), "{\"action\":\"reset\"}\n");
        return query_daemon(req, NULL, 0, 1);
    }

    if (strcmp(sub, "inspect") == 0) {
        const char *q = (argc >= 3) ? argv[2] : "Describe current display state";
        json_escape(q, esc, sizeof(esc));
        snprintf(req, sizeof(req), "{\"action\":\"inspect\",\"prompt\":\"%s\"}\n", esc);
        return query_daemon(req, NULL, 0, 1);
    }

    if (strcmp(sub, "ask") == 0) {
        if (argc < 3) {
            fprintf(stderr, "Usage: feather-ai ask \"<query>\"\n");
            return 1;
        }
        json_escape(argv[2], esc, sizeof(esc));
        snprintf(req, sizeof(req), "{\"action\":\"infer\",\"mode\":\"chat\",\"prompt\":\"%s\"}\n", esc);
        return query_daemon(req, NULL, 0, 1);
    }

    if (strcmp(sub, "run") == 0) {
        if (argc < 3) {
            fprintf(stderr, "Usage: feather-ai run \"<task>\" [--yes]\n");
            return 1;
        }
        int auto_yes = (argc >= 4 && strcmp(argv[3], "--yes") == 0);
        json_escape(argv[2], esc, sizeof(esc));
        snprintf(req, sizeof(req), "{\"action\":\"infer\",\"mode\":\"command\",\"prompt\":\"%s\"}\n", esc);

        char proposed[2048];
        if (query_daemon(req, proposed, sizeof(proposed), 0) != 0) {
            return 1;
        }
        proposed[strcspn(proposed, "\r\n")] = '\0';
        printf("[feather-ai] Proposed command: %s\n", proposed);

        if (!auto_yes) {
            printf("Execute this command? [y/N]: ");
            fflush(stdout);
            char ans[16] = {0};
            if (!fgets(ans, sizeof(ans), stdin) || (ans[0] != 'y' && ans[0] != 'Y')) {
                printf("Cancelled.\n");
                return 0;
            }
        }
        return system(proposed);
    }

    /* Default shorthand: feather-ai "<query>" */
    json_escape(argv[1], esc, sizeof(esc));
    snprintf(req, sizeof(req), "{\"action\":\"infer\",\"mode\":\"chat\",\"prompt\":\"%s\"}\n", esc);
    return query_daemon(req, NULL, 0, 1);
}
