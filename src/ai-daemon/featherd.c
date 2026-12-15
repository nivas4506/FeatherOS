/*
 * featherd - FeatherOS System AI Daemon (Milestone 3 & 4)
 *
 * Lightweight POSIX C daemon listening on /run/feather/ai.sock.
 * Speaks newline-delimited JSON-RPC for system-level AI inference,
 * diagnostics, and VLM screen inspection.
 *
 * If a local GGUF model + llama-cli is installed in /usr/share/feather/models,
 * featherd dispatches real local SLM/VLM inference to llama.cpp; otherwise
 * it falls back to a fast built-in POSIX command & diagnostics engine.
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define SOCKET_DIR "/run/feather"
#define SOCKET_PATH "/run/feather/ai.sock"
#define MODEL_DIR "/usr/share/feather/models"
#define LLAMA_SERVER_PORT 8089
#define LLAMA_IDLE_SECS 300
#define BUF_SIZE 8192

static volatile sig_atomic_t g_running = 1;
static time_t g_start_time = 0;
static pid_t g_server_pid = -1;
static time_t g_last_infer_time = 0;
static char g_server_model[512] = {0};

static void handle_signal(int sig) {
  (void)sig;
  g_running = 0;
}

static void json_escape(const char *src, char *dst, size_t dst_sz) {
  size_t j = 0;
  for (size_t i = 0; src[i] != '\0' && j + 6 < dst_sz; i++) {
    unsigned char c = (unsigned char)src[i];
    if (c == '"' || c == '\\') {
      dst[j++] = '\\';
      dst[j++] = (char)c;
    } else if (c == '\n') {
      dst[j++] = '\\';
      dst[j++] = 'n';
    } else if (c == '\r') {
      dst[j++] = '\\';
      dst[j++] = 'r';
    } else if (c == '\t') {
      dst[j++] = '\\';
      dst[j++] = 't';
    } else if (c >= 0x20) {
      dst[j++] = (char)c;
    }
  }
  dst[j] = '\0';
}

static int extract_json_string(const char *json, const char *key, char *out,
                               size_t out_sz) {
  char pattern[128];
  snprintf(pattern, sizeof(pattern), "\"%s\"", key);
  const char *p = strstr(json, pattern);
  if (!p)
    return 0;
  p += strlen(pattern);
  while (*p && (*p == ' ' || *p == '\t' || *p == ':'))
    p++;
  if (*p != '"')
    return 0;
  p++;
  size_t i = 0;
  while (*p && *p != '"' && i + 1 < out_sz) {
    if (*p == '\\' && *(p + 1)) {
      p++;
      if (*p == 'n')
        out[i++] = '\n';
      else if (*p == 't')
        out[i++] = '\t';
      else
        out[i++] = *p;
    } else {
      out[i++] = *p;
    }
    p++;
  }
  out[i] = '\0';
  return 1;
}

static void send_token(int fd, const char *token, int done) {
  char esc[BUF_SIZE];
  char line[BUF_SIZE + 64];
  json_escape(token, esc, sizeof(esc));
  int n = snprintf(line, sizeof(line), "{\"token\":\"%s\",\"done\":%s}\n", esc,
                   done ? "true" : "false");
  if (n > 0) {
    (void)write(fd, line, (size_t)n);
  }
}

static void send_stream_text(int fd, const char *text) {
  /* Stream word-by-word to match the streaming JSON-RPC contract */
  const char *p = text;
  char chunk[128];
  while (*p) {
    size_t len = 0;
    while (*p && *p != ' ' && *p != '\n' && len + 2 < sizeof(chunk)) {
      chunk[len++] = *p++;
    }
    if (*p == ' ' || *p == '\n') {
      chunk[len++] = *p++;
    }
    chunk[len] = '\0';
    if (len > 0) {
      send_token(fd, chunk, 0);
    }
  }
  send_token(fd, "", 1);
}

static void get_mem_stats(long *total_mb, long *avail_mb, long *swap_total_mb) {
  *total_mb = 0;
  *avail_mb = 0;
  *swap_total_mb = 0;
  FILE *f = fopen("/proc/meminfo", "r");
  if (!f)
    return;
  char line[256];
  while (fgets(line, sizeof(line), f)) {
    long val = 0;
    if (sscanf(line, "MemTotal: %ld kB", &val) == 1)
      *total_mb = val / 1024;
    else if (sscanf(line, "MemAvailable: %ld kB", &val) == 1)
      *avail_mb = val / 1024;
    else if (sscanf(line, "SwapTotal: %ld kB", &val) == 1)
      *swap_total_mb = val / 1024;
  }
  fclose(f);
}

static int find_gguf_model(char *path_out, size_t sz) {
  const char *env = getenv("FEATHER_MODEL_PATH");
  if (env && access(env, R_OK) == 0) {
    snprintf(path_out, sz, "%s", env);
    return 1;
  }
  FILE *fp = popen("ls " MODEL_DIR
                   "/*.gguf /mnt/feather/models/*.gguf 2>/dev/null | head -n 1",
                   "r");
  if (!fp)
    return 0;
  int found = 0;
  if (fgets(path_out, (int)sz, fp)) {
    path_out[strcspn(path_out, "\r\n")] = '\0';
    if (path_out[0] != '\0' && access(path_out, R_OK) == 0) {
      found = 1;
    }
  }
  pclose(fp);
  return found;
}

static int connect_llama_server(void) {
  int sock = socket(AF_INET, SOCK_STREAM, 0);
  if (sock < 0)
    return -1;
  struct sockaddr_in addr;
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_port = htons(LLAMA_SERVER_PORT);
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
    close(sock);
    return -1;
  }
  return sock;
}

static int llama_server_is_ready(void) {
  int sock = connect_llama_server();
  if (sock < 0)
    return 0;

  struct timeval tv = {.tv_sec = 2, .tv_usec = 0};
  setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
  setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

  static const char req[] =
      "GET /health HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n";
  if (write(sock, req, sizeof(req) - 1) < 0) {
    close(sock);
    return 0;
  }

  char resp[256];
  ssize_t n = read(sock, resp, sizeof(resp) - 1);
  close(sock);
  if (n <= 0)
    return 0;
  resp[n] = '\0';
  return strstr(resp, " 200 ") != NULL;
}

static void stop_llama_server(void) {
  if (g_server_pid > 0) {
    kill(g_server_pid, SIGTERM);
    waitpid(g_server_pid, NULL, 0);
    g_server_pid = -1;
    g_server_model[0] = '\0';
    fprintf(stderr, "[featherd] Unloaded idle llama-server to free RAM\n");
  }
}

static int ensure_llama_server(const char *model_path) {
  if (access("/usr/bin/llama-server", X_OK) != 0)
    return 0;

  /* Reuse an already-running warm server (inside this process or external) */
  if (llama_server_is_ready() &&
      (g_server_pid <= 0 || strcmp(g_server_model, model_path) == 0)) {
    g_last_infer_time = time(NULL);
    return 1;
  }

  if (g_server_pid > 0) {
    if (kill(g_server_pid, 0) == 0 && strcmp(g_server_model, model_path) == 0) {
      /* Child is still loading model; wait for /health 200 below */
    } else {
      stop_llama_server();
    }
  }

  if (g_server_pid <= 0) {
    pid_t pid = fork();
    if (pid == 0) {
      char port_str[16];
      char threads_str[16];
      long cpus = sysconf(_SC_NPROCESSORS_ONLN);
      if (cpus < 2)
        cpus = 2;
      else if (cpus > 4)
        cpus = 4;
      snprintf(port_str, sizeof(port_str), "%d", LLAMA_SERVER_PORT);
      snprintf(threads_str, sizeof(threads_str), "%ld", cpus);
      execl("/usr/bin/llama-server", "llama-server", "-m", model_path,
            "--host", "127.0.0.1", "--port", port_str, "-t", threads_str,
            "-c", "1024", "--log-disable", (char *)NULL);
      _exit(127);
    }
    if (pid < 0)
      return 0;

    g_server_pid = pid;
    snprintf(g_server_model, sizeof(g_server_model), "%s", model_path);
  }

  /* Wait up to 30s for GET /health to return HTTP 200 (not 503 Loading model) */
  for (int i = 0; i < 150; i++) {
    usleep(200000);
    int status = 0;
    if (g_server_pid > 0 && waitpid(g_server_pid, &status, WNOHANG) != 0) {
      fprintf(stderr,
              "[featherd] llama-server exited early (status=%d)\n", status);
      g_server_pid = -1;
      g_server_model[0] = '\0';
      return 0;
    }
    if (llama_server_is_ready()) {
      g_last_infer_time = time(NULL);
      fprintf(stderr, "[featherd] Warm llama-server ready (PID %d)\n",
              (int)g_server_pid);
      return 1;
    }
  }
  fprintf(stderr,
          "[featherd] llama-server timed out waiting for HTTP 200 /health\n");
  return 0;
}

static int run_llama_server_stream(int client_fd, const char *model_path,
                                   const char *prompt, int command_only) {
  if (!ensure_llama_server(model_path))
    return 0;

  int sock = connect_llama_server();
  if (sock < 0)
    return 0;

  char esc_prompt[2048];
  json_escape(prompt, esc_prompt, sizeof(esc_prompt));

  const char *sys_msg =
      command_only
          ? "Output ONLY a single POSIX shell command with no explanation or backticks."
          : "You are FeatherOS AI assistant. Be concise and helpful.";

  char body[4096];
  int blen = snprintf(
      body, sizeof(body),
      "{\"messages\":[{\"role\":\"system\",\"content\":\"%s\"},"
      "{\"role\":\"user\",\"content\":\"%s\"}],"
      "\"max_tokens\":%d,\"temperature\":%.1f,\"stream\":true}",
      sys_msg, esc_prompt, command_only ? 48 : 256, command_only ? 0.1 : 0.3);

  char req[4608];
  int rlen = snprintf(
      req, sizeof(req),
      "POST /v1/chat/completions HTTP/1.1\r\n"
      "Host: 127.0.0.1:%d\r\n"
      "Content-Type: application/json\r\n"
      "Content-Length: %d\r\n"
      "Connection: close\r\n\r\n%s",
      LLAMA_SERVER_PORT, blen, body);

  if (write(sock, req, (size_t)rlen) < 0) {
    close(sock);
    return 0;
  }

  FILE *fp = fdopen(sock, "r");
  if (!fp) {
    close(sock);
    return 0;
  }

  char line[BUF_SIZE];
  int got_output = 0;
  int in_body = 0;
  if (!fgets(line, sizeof(line), fp)) {
    fprintf(stderr, "[featherd] llama-server closed connection before status line\n");
    fclose(fp);
    return 0;
  }
  if (strstr(line, " 200 ") == NULL) {
    line[strcspn(line, "\r\n")] = '\0';
    fprintf(stderr, "[featherd] llama-server HTTP error: %s\n", line);
    fclose(fp);
    return 0;
  }
  while (fgets(line, sizeof(line), fp)) {
    if (!in_body) {
      if (strcmp(line, "\r\n") == 0 || strcmp(line, "\n") == 0)
        in_body = 1;
      continue;
    }
    if (strncmp(line, "data: [DONE]", 12) == 0)
      break;
    if (strncmp(line, "data: ", 6) == 0) {
      char tok[1024];
      if (extract_json_string(line + 6, "content", tok, sizeof(tok)) &&
          tok[0] != '\0') {
        got_output = 1;
        send_token(client_fd, tok, 0);
      }
    }
  }
  fclose(fp);
  g_last_infer_time = time(NULL);
  if (got_output) {
    send_token(client_fd, "", 1);
  }
  return got_output;
}

static int run_llama_cli(int client_fd, const char *model_path,
                         const char *prompt, int command_only) {
  const char *bin = NULL;
  if (access("/usr/bin/llama-cli", X_OK) == 0)
    bin = "/usr/bin/llama-cli";
  else if (access("/usr/local/bin/llama-cli", X_OK) == 0)
    bin = "/usr/local/bin/llama-cli";
  if (!bin)
    return 0;

  char cmd[2048];
  /* Sanitize single quotes and control chars from prompt */
  char safe_prompt[1024];
  size_t j = 0;
  for (size_t i = 0; prompt[i] && j + 1 < sizeof(safe_prompt); i++) {
    char c = prompt[i];
    safe_prompt[j++] = (c == '\'' || c == '\n' || c == '\r') ? ' ' : c;
  }
  safe_prompt[j] = '\0';

  if (command_only) {
    snprintf(cmd, sizeof(cmd),
             "%s -m '%s' --single-turn --simple-io --no-display-prompt "
             "-t 4 -c 1024 -n 48 --temp 0.1 "
             "-sys 'Output ONLY a single POSIX shell command with no explanation or backticks.' "
             "-p '%s' </dev/null 2>/dev/null",
             bin, model_path, safe_prompt);
  } else {
    snprintf(cmd, sizeof(cmd),
             "%s -m '%s' --single-turn --simple-io --no-display-prompt "
             "-t 4 -c 1024 -n 160 --temp 0.3 "
             "-sys 'You are FeatherOS AI assistant. Be concise and helpful.' "
             "-p '%s' </dev/null 2>/dev/null",
             bin, model_path, safe_prompt);
  }

  FILE *fp = popen(cmd, "r");
  if (!fp)
    return 0;
  char buf[256];
  int got_output = 0;
  while (fgets(buf, sizeof(buf), fp)) {
    /* Strip ChatML end markers if emitted */
    char *end = strstr(buf, "<|im_end|>");
    if (end)
      *end = '\0';
    if (buf[0] != '\0') {
      got_output = 1;
      send_token(client_fd, buf, 0);
    }
  }
  pclose(fp);
  if (got_output) {
    send_token(client_fd, "", 1);
  }
  return got_output;
}

static void to_lower_copy(const char *src, char *dst, size_t sz) {
  size_t i = 0;
  for (; src[i] && i + 1 < sz; i++) {
    dst[i] = (char)tolower((unsigned char)src[i]);
  }
  dst[i] = '\0';
}

static char g_chat_ctx[2048] = {0};

static void append_chat_ctx(const char *prompt) {
  if (!prompt || !prompt[0])
    return;
  char entry[512];
  snprintf(entry, sizeof(entry), "Prev Q: %.480s\n", prompt);
  size_t cur = strlen(g_chat_ctx);
  size_t add = strlen(entry);
  if (cur + add >= sizeof(g_chat_ctx)) {
    size_t half = cur / 2;
    const char *nl = strchr(g_chat_ctx + half, '\n');
    const char *keep = nl ? (nl + 1) : (g_chat_ctx + half);
    memmove(g_chat_ctx, keep, strlen(keep) + 1);
  }
  strncat(g_chat_ctx, entry, sizeof(g_chat_ctx) - strlen(g_chat_ctx) - 1);
}

static void handle_infer(int fd, const char *prompt, int command_only) {
  char full_prompt[3072];
  if (!command_only && g_chat_ctx[0]) {
    snprintf(full_prompt, sizeof(full_prompt), "%sCurrent Q: %s", g_chat_ctx,
             prompt);
  } else {
    snprintf(full_prompt, sizeof(full_prompt), "%s", prompt);
  }
  if (!command_only)
    append_chat_ctx(prompt);

  char model_path[512];
  if (find_gguf_model(model_path, sizeof(model_path))) {
    if (run_llama_server_stream(fd, model_path, full_prompt, command_only) ||
        run_llama_cli(fd, model_path, full_prompt, command_only)) {
      return;
    }
  }

  char lower[1024];
  to_lower_copy(prompt, lower, sizeof(lower));

  const char *cmd = NULL;
  if (strstr(lower, "disk") || strstr(lower, "storage") ||
      strstr(lower, "space")) {
    cmd = "df -h";
  } else if (strstr(lower, "memory") || strstr(lower, "ram") ||
             strstr(lower, "swap")) {
    cmd = "free -h";
  } else if (strstr(lower, "process") || strstr(lower, "cpu") ||
             strstr(lower, "running")) {
    cmd = "ps aux";
  } else if (strstr(lower, "kernel") || strstr(lower, "version") ||
             strstr(lower, "uname")) {
    cmd = "uname -a";
  } else if (strstr(lower, "ip") || strstr(lower, "network") ||
             strstr(lower, "interface")) {
    cmd = "ip addr show";
  } else if (strstr(lower, "log") && strstr(lower, "error")) {
    cmd = "dmesg | grep -iE 'err|fail|warn' | tail -n 20";
  } else if (strstr(lower, "dmesg") || strstr(lower, "boot")) {
    cmd = "dmesg | tail -n 25";
  } else if (strstr(lower, "gpu") || strstr(lower, "drm") ||
             strstr(lower, "display")) {
    cmd = "ls -la /dev/dri /dev/fb* 2>&1";
  } else if (strstr(lower, "file") || strstr(lower, "list") ||
             strstr(lower, "dir")) {
    cmd = "ls -la";
  } else if (strstr(lower, "uptime") || strstr(lower, "load")) {
    cmd = "uptime";
  } else if (strstr(lower, "zram")) {
    cmd = "cat /proc/swaps";
  } else if (strstr(lower, "weston") || strstr(lower, "wayland")) {
    cmd = "cat /var/log/weston.log | tail -n 20";
  }

  if (cmd) {
    if (command_only) {
      send_stream_text(fd, cmd);
    } else {
      char reply[512];
      snprintf(reply, sizeof(reply),
               "Suggested POSIX command:\n  %s\n\nTip: Run `feather-ai run "
               "\"%s\"` to execute with confirmation.",
               cmd, prompt);
      send_stream_text(fd, reply);
    }
    return;
  }

  if (command_only) {
    send_stream_text(fd, "uname -a && free -h");
  } else {
    char reply[1024];
    snprintf(reply, sizeof(reply),
             "FeatherOS AI Core (featherd) received: \"%s\"\n"
             "Backend: built-in fast system engine (drop any .gguf model into "
             "%s for full llama.cpp SLM inference).\n"
             "Try asking about: disk space, memory/zram, processes, network, "
             "GPU/DRM, boot logs, or run `feather-ai diagnose`.",
             prompt, MODEL_DIR);
    send_stream_text(fd, reply);
  }
}

static void handle_status(int fd) {
  long total_mb = 0, avail_mb = 0, swap_mb = 0;
  get_mem_stats(&total_mb, &avail_mb, &swap_mb);
  char model_path[512];
  int has_gguf = find_gguf_model(model_path, sizeof(model_path));
  long uptime = (long)(time(NULL) - g_start_time);

  char out[1024];
  snprintf(out, sizeof(out),
           "FeatherOS AI Daemon (featherd)\n"
           "  Status:   ONLINE (PID %d, uptime %lds)\n"
           "  Socket:   %s\n"
           "  Backend:  %s\n"
           "  Model:    %s\n"
           "  RAM:      %ld MB available / %ld MB total\n"
           "  zRAM/Swp: %ld MB\n",
           (int)getpid(), uptime, SOCKET_PATH,
           has_gguf ? "llama.cpp (GGUF)" : "builtin-system-engine (GGUF ready)",
           has_gguf ? model_path : "(none mounted in " MODEL_DIR ")", avail_mb,
           total_mb, swap_mb);
  send_stream_text(fd, out);
}

static void handle_diagnose(int fd) {
  long total_mb = 0, avail_mb = 0, swap_mb = 0;
  get_mem_stats(&total_mb, &avail_mb, &swap_mb);

  int has_drm = (access("/dev/dri/card0", F_OK) == 0);
  int has_fb = (access("/dev/fb0", F_OK) == 0);
  int has_wayland = 0;
  FILE *fp = popen("pidof weston 2>/dev/null", "r");
  if (fp) {
    char buf[64];
    if (fgets(buf, sizeof(buf), fp) && isdigit((unsigned char)buf[0])) {
      has_wayland = 1;
    }
    pclose(fp);
  }

  char dmesg_errs[1024] = "  (no critical kernel errors detected)\n";
  fp = popen("dmesg 2>/dev/null | grep -iE 'error|fail|panic|oom' | tail -n 5",
             "r");
  if (fp) {
    char tmp[1024] = {0};
    size_t n = fread(tmp, 1, sizeof(tmp) - 1, fp);
    pclose(fp);
    if (n > 0) {
      snprintf(dmesg_errs, sizeof(dmesg_errs), "%s", tmp);
    }
  }

  char report[2048];
  snprintf(report, sizeof(report),
           "=== FeatherOS System Health Summary ===\n"
           "Memory:    %ld MB free / %ld MB total (Swap/zRAM: %ld MB)\n"
           "Graphics:  DRM(/dev/dri/card0)=%s | FB(/dev/fb0)=%s | Weston=%s\n"
           "Recent kernel alerts:\n%s",
           avail_mb, total_mb, swap_mb, has_drm ? "OK" : "MISSING",
           has_fb ? "OK" : "NONE", has_wayland ? "RUNNING" : "STOPPED",
           dmesg_errs);
  send_stream_text(fd, report);
}

static int find_vlm_models(char *model_out, size_t msz, char *mmproj_out,
                           size_t psz) {
  FILE *fp = popen("ls " MODEL_DIR "/vlm/*SmolVLM*.gguf /mnt/feather/models/vlm/*SmolVLM*.gguf 2>/dev/null | grep -v mmproj | head -n 1",
                   "r");
  if (!fp)
    return 0;
  model_out[0] = '\0';
  if (fgets(model_out, (int)msz, fp))
    model_out[strcspn(model_out, "\r\n")] = '\0';
  pclose(fp);

  fp = popen("ls " MODEL_DIR "/vlm/*mmproj*.gguf /mnt/feather/models/vlm/*mmproj*.gguf 2>/dev/null | head -n 1",
             "r");
  if (!fp)
    return 0;
  mmproj_out[0] = '\0';
  if (fgets(mmproj_out, (int)psz, fp))
    mmproj_out[strcspn(mmproj_out, "\r\n")] = '\0';
  pclose(fp);

  return (model_out[0] != '\0' && mmproj_out[0] != '\0' &&
          access(model_out, R_OK) == 0 && access(mmproj_out, R_OK) == 0);
}

static void handle_inspect(int fd, const char *question) {
  char capture_out[1024] = {0};
  FILE *fp =
      popen("/usr/bin/feather-capture /tmp/feather_screen.ppm 2>&1", "r");
  if (fp) {
    size_t n = fread(capture_out, 1, sizeof(capture_out) - 1, fp);
    capture_out[n] = '\0';
    pclose(fp);
  } else {
    snprintf(capture_out, sizeof(capture_out), "feather-capture unavailable\n");
  }

  const char *q =
      question[0] ? question : "Describe what is visible on this screen.";
  char vlm_model[512], mmproj[512];
  if (access("/usr/bin/llama-mtmd-cli", X_OK) == 0 &&
      find_vlm_models(vlm_model, sizeof(vlm_model), mmproj, sizeof(mmproj))) {
    char safe_q[512];
    size_t j = 0;
    for (size_t i = 0; q[i] && j + 1 < sizeof(safe_q); i++) {
      safe_q[j++] = (q[i] == '\'' || q[i] == '\n' || q[i] == '\r') ? ' ' : q[i];
    }
    safe_q[j] = '\0';

    char header[1024];
    snprintf(header, sizeof(header),
             "=== FeatherOS Multimodal VLM (SmolVLM-256M) ===\n%s\nVLM Analysis:\n",
             capture_out);
    send_stream_text(fd, header);

    char cmd[2048];
    snprintf(cmd, sizeof(cmd),
             "/usr/bin/llama-mtmd-cli -m '%s' --mmproj '%s' --image /tmp/feather_screen.ppm "
             "-t 2 -n 96 --temp 0.2 -p '%s' </dev/null 2>/dev/null",
             vlm_model, mmproj, safe_q);
    FILE *vfp = popen(cmd, "r");
    if (vfp) {
      char buf[256];
      while (fgets(buf, sizeof(buf), vfp)) {
        send_token(fd, buf, 0);
      }
      pclose(vfp);
      send_token(fd, "", 1);
      return;
    }
  }

  char report[2048];
  snprintf(
      report, sizeof(report),
      "=== FeatherOS VLM Screen Context (Milestone 4) ===\n"
      "Query: %s\n"
      "Capture Pipeline:\n%s\n"
      "VLM Status: Framebuffer/DRM snapshot saved at /tmp/feather_screen.ppm.\n"
      "Tip: Mount SmolVLM-256M GGUF + mmproj in %s/vlm/ for multimodal vision "
      "reasoning.\n",
      q, capture_out, MODEL_DIR);
  send_stream_text(fd, report);
}

static void handle_client(int client_fd) {
  char buf[BUF_SIZE];
  ssize_t n = read(client_fd, buf, sizeof(buf) - 1);
  if (n <= 0)
    return;
  buf[n] = '\0';

  char action[64] = {0};
  char prompt[1024] = {0};
  char mode[64] = {0};

  (void)extract_json_string(buf, "action", action, sizeof(action));
  (void)extract_json_string(buf, "prompt", prompt, sizeof(prompt));
  (void)extract_json_string(buf, "mode", mode, sizeof(mode));

  if (strcmp(action, "status") == 0) {
    handle_status(client_fd);
  } else if (strcmp(action, "diagnose") == 0) {
    handle_diagnose(client_fd);
  } else if (strcmp(action, "inspect") == 0) {
    handle_inspect(client_fd, prompt);
  } else if (strcmp(action, "reset") == 0) {
    g_chat_ctx[0] = '\0';
    send_stream_text(client_fd, "Conversation memory cleared.");
  } else if (strcmp(action, "infer") == 0) {
    int cmd_only = (strcmp(mode, "command") == 0);
    handle_infer(client_fd, prompt, cmd_only);
  } else {
    send_stream_text(
        client_fd,
        "Unknown action. Supported: status, infer, diagnose, inspect.");
  }
}

int main(void) {
  signal(SIGINT, handle_signal);
  signal(SIGTERM, handle_signal);
  signal(SIGPIPE, SIG_IGN);

  g_start_time = time(NULL);

  mkdir(SOCKET_DIR, 0755);
  unlink(SOCKET_PATH);

  int server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
  if (server_fd < 0) {
    perror("featherd: socket");
    return 1;
  }

  struct sockaddr_un addr;
  memset(&addr, 0, sizeof(addr));
  addr.sun_family = AF_UNIX;
  snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", SOCKET_PATH);

  if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
    perror("featherd: bind");
    close(server_fd);
    return 1;
  }

  chmod(SOCKET_PATH, 0666);

  if (listen(server_fd, 16) < 0) {
    perror("featherd: listen");
    close(server_fd);
    return 1;
  }

  fprintf(stderr, "[featherd] Listening on %s (PID %d)\n", SOCKET_PATH,
          (int)getpid());

  while (g_running) {
    /* Periodically reap idle llama-server to reclaim RAM */
    if (g_server_pid > 0 && (time(NULL) - g_last_infer_time) > LLAMA_IDLE_SECS) {
      stop_llama_server();
    }

    fd_set rfds;
    FD_ZERO(&rfds);
    FD_SET(server_fd, &rfds);
    struct timeval tv = {5, 0};
    int sel = select(server_fd + 1, &rfds, NULL, NULL, &tv);
    if (sel < 0) {
      if (errno == EINTR)
        continue;
      break;
    }
    if (sel == 0)
      continue;

    int client_fd = accept(server_fd, NULL, NULL);
    if (client_fd < 0) {
      if (errno == EINTR)
        continue;
      break;
    }
    handle_client(client_fd);
    close(client_fd);
  }

  stop_llama_server();
  close(server_fd);
  unlink(SOCKET_PATH);
  return 0;
}
