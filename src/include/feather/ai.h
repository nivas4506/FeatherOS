/*
 * feather/ai.h - FeatherOS v0.8 Native C AI SDK Header
 * Provides lightweight helpers to check featherd availability and query
 * local SLM/VLM or indexed RAG from any C/GTK3 application.
 */
#ifndef FEATHER_AI_H
#define FEATHER_AI_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static inline int feather_ai_online(void) {
  return access("/run/feather/ai.sock", F_OK) == 0 ? 1 : 0;
}

static inline int feather_ai_run_cmd(const char *cmd, char *out,
                                       size_t out_sz) {
  if (!out || out_sz == 0)
    return -1;
  out[0] = '\0';
  FILE *fp = popen(cmd, "r");
  if (!fp)
    return -1;
  size_t used = 0;
  char buf[256];
  while (used + 1 < out_sz && fgets(buf, sizeof(buf), fp)) {
    size_t len = strlen(buf);
    if (used + len >= out_sz)
      len = out_sz - used - 1;
    memcpy(out + used, buf, len);
    used += len;
    out[used] = '\0';
  }
  return pclose(fp);
}

static inline int feather_ai_ask(const char *prompt, char *out, size_t out_sz) {
  if (!prompt || !out || out_sz == 0)
    return -1;
  char cmd[2048];
  snprintf(cmd, sizeof(cmd), "/usr/bin/feather-ai ask '%s' 2>&1", prompt);
  return feather_ai_run_cmd(cmd, out, out_sz);
}

static inline int feather_ai_rag(const char *query, char *out, size_t out_sz) {
  if (!query || !out || out_sz == 0)
    return -1;
  char cmd[2048];
  snprintf(cmd, sizeof(cmd), "/usr/bin/feather-rag '%s' 2>&1", query);
  return feather_ai_run_cmd(cmd, out, out_sz);
}

#endif /* FEATHER_AI_H */
