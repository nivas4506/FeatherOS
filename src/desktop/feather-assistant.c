/*
 * feather-assistant - FeatherOS Native GTK3/Wayland AI Assistant (Super+Space)
 *
 * Floating Spotlight-style GUI for:
 *   - Chatting with local SLM (SmolLM2-135M via featherd)
 *   - One-click Live Screen Inspection (grim + SmolVLM-256M via feather-ai
 * inspect)
 *   - One-click System Health Diagnosis (feather-ai diagnose)
 *   - Viewing AI Daemon & Memory Status (feather-ai status)
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "feather-theme.h"
#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct {
  GtkWidget *window;
  GtkWidget *text_view;
  GtkTextBuffer *buffer;
  GtkWidget *entry;
  GtkWidget *send_btn;
  GtkWidget *status_lbl;
  GtkWidget *model_combo;
  gboolean busy;
} AssistantApp;

typedef struct {
  AssistantApp *app;
  char *cmd;
  char *header;
} WorkerJob;

typedef struct {
  AssistantApp *app;
  char *text;
  gboolean done;
} UiUpdate;

static void save_chat_line(const char *text) {
  if (!text || !text[0])
    return;
  const char *home = g_get_home_dir();
  char dir[512], path[576];
  snprintf(dir, sizeof(dir), "%s/.local/share/featheros/chats", home ? home : "/tmp");
  g_mkdir_with_parents(dir, 0755);
  snprintf(path, sizeof(path), "%s/session.log", dir);
  FILE *fp = fopen(path, "a");
  if (fp) {
    fputs(text, fp);
    fclose(fp);
  }
}

static void load_chat_history(AssistantApp *app) {
  const char *home = g_get_home_dir();
  char path[576];
  snprintf(path, sizeof(path), "%s/.local/share/featheros/chats/session.log",
           home ? home : "/tmp");
  gchar *contents = NULL;
  gsize len = 0;
  if (g_file_get_contents(path, &contents, &len, NULL) && contents && len > 0) {
    const char *tail = (len > 3072) ? (contents + len - 3072) : contents;
    GtkTextIter end;
    gtk_text_buffer_get_end_iter(app->buffer, &end);
    gtk_text_buffer_insert(app->buffer, &end, "\n--- Previous Session ---\n", -1);
    gtk_text_buffer_insert(app->buffer, &end, tail, -1);
  }
  g_free(contents);
}

static void append_text(AssistantApp *app, const char *text) {
  save_chat_line(text);
  GtkTextIter end;
  gtk_text_buffer_get_end_iter(app->buffer, &end);
  gtk_text_buffer_insert(app->buffer, &end, text, -1);
  GtkTextMark *mark =
      gtk_text_buffer_create_mark(app->buffer, NULL, &end, FALSE);
  gtk_text_view_scroll_to_mark(GTK_TEXT_VIEW(app->text_view), mark, 0.0, FALSE,
                               0.0, 1.0);
  gtk_text_buffer_delete_mark(app->buffer, mark);
}

static gboolean apply_ui_update(gpointer data) {
  UiUpdate *u = (UiUpdate *)data;
  if (u->text) {
    append_text(u->app, u->text);
    g_free(u->text);
  }
  if (u->done) {
    append_text(u->app, "\n");
    u->app->busy = FALSE;
    gtk_widget_set_sensitive(u->app->send_btn, TRUE);
    gtk_widget_set_sensitive(u->app->entry, TRUE);
    gtk_label_set_text(GTK_LABEL(u->app->status_lbl),
                       "Ready  •  featherd (/run/feather/ai.sock)");
    gtk_widget_grab_focus(u->app->entry);
  }
  g_free(u);
  return G_SOURCE_REMOVE;
}

static gpointer worker_thread(gpointer data) {
  WorkerJob *job = (WorkerJob *)data;
  FILE *fp = popen(job->cmd, "r");
  if (!fp) {
    UiUpdate *u = g_new0(UiUpdate, 1);
    u->app = job->app;
    u->text = g_strdup("[Error] Could not invoke feather-ai.\n");
    u->done = TRUE;
    g_idle_add(apply_ui_update, u);
  } else {
    char buf[128];
    ssize_t n;
    int fd = fileno(fp);
    while ((n = read(fd, buf, sizeof(buf) - 1)) > 0) {
      buf[n] = '\0';
      UiUpdate *u = g_new0(UiUpdate, 1);
      u->app = job->app;
      u->text = g_strdup(buf);
      u->done = FALSE;
      g_idle_add(apply_ui_update, u);
    }
    pclose(fp);
    UiUpdate *done = g_new0(UiUpdate, 1);
    done->app = job->app;
    done->text = NULL;
    done->done = TRUE;
    g_idle_add(apply_ui_update, done);
  }
  g_free(job->cmd);
  g_free(job->header);
  g_free(job);
  return NULL;
}

static void launch_command(AssistantApp *app, const char *header,
                           const char *cmd, const char *status_msg) {
  if (app->busy)
    return;
  app->busy = TRUE;
  gtk_widget_set_sensitive(app->send_btn, FALSE);
  gtk_widget_set_sensitive(app->entry, FALSE);
  gtk_label_set_text(GTK_LABEL(app->status_lbl), status_msg);
  append_text(app, header);

  WorkerJob *job = g_new0(WorkerJob, 1);
  job->app = app;
  job->header = g_strdup(header);
  job->cmd = g_strdup(cmd);
  g_thread_new("feather-ai-worker", worker_thread, job);
}

static void on_send(GtkWidget *w, gpointer data) {
  (void)w;
  AssistantApp *app = (AssistantApp *)data;
  const char *prompt = gtk_entry_get_text(GTK_ENTRY(app->entry));
  if (!prompt || !prompt[0])
    return;

  /* Sanitize single quotes for shell */
  GString *safe = g_string_new("");
  for (const char *p = prompt; *p; p++) {
    if (*p == '\'')
      g_string_append(safe, "'\\''");
    else
      g_string_append_c(safe, *p);
  }

  char *header = g_strdup_printf("\n▸ You: %s\n", prompt);
  if (strncmp(prompt, "/agent ", 7) == 0 && prompt[7] != '\0') {
    gchar *qgoal = g_shell_quote(prompt + 7);
    char pcmd[1536];
    snprintf(pcmd, sizeof(pcmd),
             "sh -c 'CTX=$(/usr/bin/feather-rag %s 2>/dev/null | head -c 1200); "
             "/usr/bin/feather-ai ask \"Goal: %s. Context: $CTX. Output ONLY 1 safe diagnostic/action POSIX command on line 1, then a 2-sentence plan.\"' 2>/dev/null",
             qgoal, prompt + 7);
    g_free(qgoal);
    gtk_entry_set_text(GTK_ENTRY(app->entry), "");
    append_text(app, header);
    g_free(header);
    FILE *pfp = popen(pcmd, "r");
    char line1[512] = {0};
    GString *plan = g_string_new("");
    if (pfp) {
      char buf[512];
      int lno = 0;
      while (fgets(buf, sizeof(buf), pfp)) {
        if (lno == 0) {
          snprintf(line1, sizeof(line1), "%s", buf);
          size_t l = strlen(line1);
          while (l > 0 && (line1[l - 1] == '\n' || line1[l - 1] == '\r'))
            line1[--l] = '\0';
        }
        g_string_append(plan, buf);
        lno++;
      }
      pclose(pfp);
    }
    append_text(app, plan->str);
    append_text(app, "\n");
    if (line1[0]) {
      GtkWidget *dlg = gtk_message_dialog_new(
          GTK_WINDOW(app->window), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION,
          GTK_BUTTONS_YES_NO, "Safe Agent Mode: Execute proposed step?");
      gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dlg), "%s", line1);
      gint resp = gtk_dialog_run(GTK_DIALOG(dlg));
      gtk_widget_destroy(dlg);
      if (resp == GTK_RESPONSE_YES) {
        char *runcmd = g_strdup_printf("%s 2>&1", line1);
        launch_command(app, "▸ Agent executing approved step...\n", runcmd,
                       "Safe Agent running step...");
        g_free(runcmd);
      } else {
        append_text(app, "[Agent step cancelled by user]\n");
      }
    }
    g_string_free(plan, TRUE);
    g_string_free(safe, TRUE);
    return;
  }
  if (strncmp(prompt, "/run ", 5) == 0 && prompt[5] != '\0') {
    gchar *qtask = g_shell_quote(prompt + 5);
    char pcmd[1024];
    snprintf(pcmd, sizeof(pcmd),
             "/usr/bin/feather-ai ask \"Output ONLY one safe POSIX command (no "
             "markdown) to: %s\" 2>/dev/null | head -n 1",
             qtask);
    g_free(qtask);
    gtk_entry_set_text(GTK_ENTRY(app->entry), "");
    append_text(app, header);
    g_free(header);
    FILE *pfp = popen(pcmd, "r");
    char proposed[512] = {0};
    if (pfp) {
      if (fgets(proposed, sizeof(proposed), pfp)) {
        size_t l = strlen(proposed);
        while (l > 0 && (proposed[l - 1] == '\n' || proposed[l - 1] == '\r'))
          proposed[--l] = '\0';
      }
      pclose(pfp);
    }
    if (proposed[0]) {
      GtkWidget *dlg = gtk_message_dialog_new(
          GTK_WINDOW(app->window), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION,
          GTK_BUTTONS_YES_NO, "Run proposed Feather AI command?");
      gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dlg), "%s",
                                               proposed);
      gint resp = gtk_dialog_run(GTK_DIALOG(dlg));
      gtk_widget_destroy(dlg);
      if (resp == GTK_RESPONSE_YES) {
        char *runcmd = g_strdup_printf("%s 2>&1", proposed);
        launch_command(app, "▸ Executing confirmed command...\n", runcmd,
                       "Running confirmed command...");
        g_free(runcmd);
      } else {
        append_text(app, "[Cancelled by user]\n");
      }
    } else {
      append_text(app, "[No command proposed]\n");
    }
    g_string_free(safe, TRUE);
    return;
  }
  const char *mode_id =
      gtk_combo_box_get_active_id(GTK_COMBO_BOX(app->model_combo));
  char *cmd = NULL;
  if (mode_id && strcmp(mode_id, "vision") == 0) {
    (void)system("grim /tmp/feather_screen.png >/dev/null 2>&1");
    cmd = g_strdup("/usr/bin/feather-ai inspect /tmp/feather_screen.png 2>&1");
  } else if (mode_id && strcmp(mode_id, "code") == 0) {
    cmd = g_strdup_printf("/usr/bin/feather-ai ask 'Respond concisely with "
                          "clean code or shell commands. %s' 2>&1",
                          safe->str);
  } else if (mode_id && g_str_has_suffix(mode_id, ".gguf")) {
    cmd = g_strdup_printf(
        "llama-cli -m /usr/share/feather/models/%s -p '%s' -n 192 2>&1",
        mode_id, safe->str);
  } else {
    cmd = g_strdup_printf("/usr/bin/feather-ai ask '%s' 2>&1", safe->str);
  }
  gtk_entry_set_text(GTK_ENTRY(app->entry), "");
  launch_command(app, header, cmd,
                 "Streaming from local SLM (SmolLM2-135M)...");
  g_free(header);
  g_free(cmd);
  g_string_free(safe, TRUE);
}

static void on_status_btn(GtkWidget *w, gpointer data) {
  (void)w;
  launch_command((AssistantApp *)data, "\n▸ AI Status:\n",
                 "/usr/bin/feather-ai status 2>&1",
                 "Querying featherd status...");
}

static void on_diagnose_btn(GtkWidget *w, gpointer data) {
  (void)w;
  launch_command((AssistantApp *)data, "\n▸ System Diagnosis:\n",
                 "/usr/bin/feather-ai diagnose 2>&1",
                 "Analyzing kernel, DRM, and memory...");
}

static void on_inspect_btn(GtkWidget *w, gpointer data) {
  (void)w;
  launch_command((AssistantApp *)data, "\n▸ Live Screen Inspection (VLM):\n",
                 "/usr/bin/feather-ai inspect 'Describe what is visible on "
                 "this screen' 2>&1",
                 "Capturing Wayland screen & running SmolVLM-256M...");
}

static void on_clear_btn(GtkWidget *w, gpointer data) {
  (void)w;
  AssistantApp *app = (AssistantApp *)data;
  gtk_text_buffer_set_text(app->buffer,
                           "FeatherOS AI Assistant ready. Ask anything or pick "
                           "a quick action above.\n",
                           -1);
}

static void on_attach_btn(GtkWidget *w, gpointer data) {
  (void)w;
  AssistantApp *app = (AssistantApp *)data;
  if (app->busy)
    return;
  GtkWidget *dlg = gtk_file_chooser_dialog_new(
      "Attach File or Image for Feather AI", GTK_WINDOW(app->window),
      GTK_FILE_CHOOSER_ACTION_OPEN, "_Cancel", GTK_RESPONSE_CANCEL, "_Analyze",
      GTK_RESPONSE_ACCEPT, NULL);
  if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
    char *fname = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg));
    if (fname) {
      gchar *qname = g_shell_quote(fname);
      size_t len = strlen(fname);
      gboolean is_img =
          (len > 4 && (g_ascii_strcasecmp(fname + len - 4, ".png") == 0 ||
                       g_ascii_strcasecmp(fname + len - 4, ".jpg") == 0)) ||
          (len > 5 && g_ascii_strcasecmp(fname + len - 5, ".jpeg") == 0);
      char hdr[600], cmd[1200];
      snprintf(hdr, sizeof(hdr), "\n[Attached: %s]\n", fname);
      if (is_img) {
        snprintf(cmd, sizeof(cmd), "/usr/bin/feather-ai inspect %s 2>&1",
                 qname);
        launch_command(app, hdr, cmd, "Analyzing image with SmolVLM...");
      } else {
        snprintf(cmd, sizeof(cmd),
                 "/usr/bin/feather-ai \"Summarize and explain this file:\" < "
                 "%s 2>&1",
                 qname);
        launch_command(app, hdr, cmd, "Analyzing file with local SLM...");
      }
      g_free(qname);
      g_free(fname);
    }
  }
  gtk_widget_destroy(dlg);
}

static void on_rag_btn(GtkWidget *w, gpointer data) {
  (void)w;
  AssistantApp *app = (AssistantApp *)data;
  const char *q = gtk_entry_get_text(GTK_ENTRY(app->entry));
  if (!q || !q[0]) {
    append_text(app, "\n[Docs RAG] Type a question in the input box, then "
                     "click 'Docs RAG'.\n");
    return;
  }
  gchar *quoted = g_shell_quote(q);
  char *hdr = g_strdup_printf("\n▸ Docs RAG: %s\n", q);
  char *cmd = g_strdup_printf("/usr/bin/feather-rag %s 2>&1", quoted);
  g_free(quoted);
  gtk_entry_set_text(GTK_ENTRY(app->entry), "");
  launch_command(app, hdr, cmd,
                 "Searching local files + querying local SLM...");
  g_free(hdr);
  g_free(cmd);
}

static void on_speak_btn(GtkWidget *w, gpointer data) {
  (void)w;
  AssistantApp *app = (AssistantApp *)data;
  GtkTextIter start, end;
  gtk_text_buffer_get_bounds(app->buffer, &start, &end);
  gchar *txt = gtk_text_buffer_get_text(app->buffer, &start, &end, FALSE);
  if (txt && txt[0]) {
    const char *last = strrchr(txt, '\n');
    const char *speak_src = (last && last > txt) ? txt : txt;
    gchar *q = g_shell_quote(speak_src);
    char cmd[2048];
    snprintf(cmd, sizeof(cmd),
             "sh -c \"pkill espeak-ng 2>/dev/null; printf '%%s' %s | tail -n 8 "
             "| espeak-ng -s 165 >/dev/null 2>&1 &\"",
             q);
    g_free(q);
    (void)system(cmd);
    gtk_label_set_text(GTK_LABEL(app->status_lbl),
                       "Speaking output via espeak-ng...");
  }
  g_free(txt);
}

static void on_voice_btn(GtkWidget *w, gpointer data) {
  (void)w;
  AssistantApp *app = (AssistantApp *)data;
  if (app->busy)
    return;
  if (access("/usr/bin/whisper-cli", X_OK) != 0) {
    append_text(app, "\n[Voice STT] Build with WITH_WHISPER=1 to enable "
                     "offline Whisper speech-to-text.\n");
    return;
  }
  launch_command(
      app, "\n▸ [Listening 4s via mic...]\n",
      "arecord -d 4 -f S16_LE -r 16000 -c 1 /tmp/feather_voice.wav 2>/dev/null "
      "&& "
      "/usr/bin/whisper-cli -m /usr/share/feather/models/ggml-tiny.en.bin -f "
      "/tmp/feather_voice.wav -nt 2>&1",
      "Transcribing voice with Whisper...");
}

static void on_copy_btn(GtkWidget *w, gpointer data) {
  (void)w;
  AssistantApp *app = (AssistantApp *)data;
  GtkTextIter start, end;
  gtk_text_buffer_get_bounds(app->buffer, &start, &end);
  gchar *txt = gtk_text_buffer_get_text(app->buffer, &start, &end, FALSE);
  if (txt && txt[0]) {
    GtkClipboard *cb = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
    gtk_clipboard_set_text(cb, txt, -1);
    gtk_label_set_text(GTK_LABEL(app->status_lbl),
                       "Copied transcript to clipboard.");
  }
  g_free(txt);
}

static gboolean on_key_press(GtkWidget *w, GdkEventKey *ev, gpointer data) {
  (void)w;
  (void)data;
  if (ev->keyval == GDK_KEY_Escape) {
    gtk_main_quit();
    return TRUE;
  }
  return FALSE;
}

static void apply_css(void) {
  const char *css =
      ".hdr { padding: 12px 16px 8px 16px; border-bottom: 1px solid rgba(148, "
      "163, 184, 0.14); }"
      ".hdr-title { font-size: 16px; font-weight: bold; color: #7cc4ff; }"
      ".chip { background-image: none; background-color: #162038; color: "
      "#dbe7fa; border: 1px solid rgba(124, 196, 255, 0.22); border-radius: "
      "7px; padding: 5px 10px; font-size: 12px; }"
      ".chip:hover { background-color: #23355b; color: #ffffff; }"
      ".send-btn { background-image: none; background-color: #2563eb; color: "
      "#ffffff; border: 1px solid #3b82f6; border-radius: 8px; padding: 8px "
      "16px; font-weight: bold; }"
      ".send-btn:hover { background-color: #1d4ed8; }"
      ".status-bar { font-size: 11px; color: #94a3b8; padding: 4px 14px 8px "
      "14px; }";

  feather_apply_theme(css);
}

int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  apply_css();

  AssistantApp app;
  memset(&app, 0, sizeof(app));

  app.window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(app.window), "Feather AI Assistant");
  gtk_window_set_default_size(GTK_WINDOW(app.window), 680, 480);
  gtk_window_set_position(GTK_WINDOW(app.window), GTK_WIN_POS_CENTER);
  g_signal_connect(app.window, "destroy", G_CALLBACK(gtk_main_quit), NULL);
  g_signal_connect(app.window, "key-press-event", G_CALLBACK(on_key_press),
                   &app);

  GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
  gtk_container_add(GTK_CONTAINER(app.window), vbox);

  /* Header + Quick Actions */
  GtkWidget *hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_style_context_add_class(gtk_widget_get_style_context(hdr), "hdr");
  gtk_box_pack_start(GTK_BOX(vbox), hdr, FALSE, FALSE, 0);

  GtkWidget *title = gtk_label_new("✦ Feather AI");
  gtk_style_context_add_class(gtk_widget_get_style_context(title), "hdr-title");
  gtk_box_pack_start(GTK_BOX(hdr), title, FALSE, FALSE, 4);

  app.model_combo = gtk_combo_box_text_new();
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(app.model_combo), "auto",
                            "Auto SLM");
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(app.model_combo), "code",
                            "Code / Reasoning");
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(app.model_combo), "vision",
                            "Vision VLM");
  GDir *mdir = g_dir_open("/usr/share/feather/models", 0, NULL);
  if (mdir) {
    const char *mf;
    while ((mf = g_dir_read_name(mdir)) != NULL) {
      if (g_str_has_suffix(mf, ".gguf"))
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(app.model_combo), mf, mf);
    }
    g_dir_close(mdir);
  }
  gtk_combo_box_set_active_id(GTK_COMBO_BOX(app.model_combo), "auto");
  gtk_box_pack_start(GTK_BOX(hdr), app.model_combo, FALSE, FALSE, 2);

  GtkWidget *b_status = gtk_button_new_with_label("Status");
  GtkWidget *b_diag = gtk_button_new_with_label("Diagnose");
  GtkWidget *b_insp = gtk_button_new_with_label("Inspect Screen");
  GtkWidget *b_attach = gtk_button_new_with_label("Attach File");
  GtkWidget *b_rag = gtk_button_new_with_label("Docs RAG");
  GtkWidget *b_speak = gtk_button_new_with_label("Speak");
  GtkWidget *b_voice = gtk_button_new_with_label("Voice");
  GtkWidget *b_copy = gtk_button_new_with_label("Copy");
  GtkWidget *b_clr = gtk_button_new_with_label("Clear");
  GtkWidget *chips[] = {b_status, b_diag,  b_insp, b_attach, b_rag,
                        b_speak,  b_voice, b_copy, b_clr};
  for (int i = 0; i < 9; i++) {
    gtk_style_context_add_class(gtk_widget_get_style_context(chips[i]), "chip");
  }
  g_signal_connect(b_status, "clicked", G_CALLBACK(on_status_btn), &app);
  g_signal_connect(b_diag, "clicked", G_CALLBACK(on_diagnose_btn), &app);
  g_signal_connect(b_insp, "clicked", G_CALLBACK(on_inspect_btn), &app);
  g_signal_connect(b_attach, "clicked", G_CALLBACK(on_attach_btn), &app);
  g_signal_connect(b_rag, "clicked", G_CALLBACK(on_rag_btn), &app);
  g_signal_connect(b_speak, "clicked", G_CALLBACK(on_speak_btn), &app);
  g_signal_connect(b_voice, "clicked", G_CALLBACK(on_voice_btn), &app);
  g_signal_connect(b_copy, "clicked", G_CALLBACK(on_copy_btn), &app);
  g_signal_connect(b_clr, "clicked", G_CALLBACK(on_clear_btn), &app);

  gtk_box_pack_end(GTK_BOX(hdr), b_clr, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(hdr), b_copy, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(hdr), b_voice, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(hdr), b_speak, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(hdr), b_rag, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(hdr), b_attach, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(hdr), b_insp, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(hdr), b_diag, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(hdr), b_status, FALSE, FALSE, 0);

  /* Output scroll area */
  GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                 GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
  gtk_box_pack_start(GTK_BOX(vbox), scroll, TRUE, TRUE, 8);

  app.text_view = gtk_text_view_new();
  gtk_text_view_set_editable(GTK_TEXT_VIEW(app.text_view), FALSE);
  gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(app.text_view), GTK_WRAP_WORD_CHAR);
  gtk_text_view_set_left_margin(GTK_TEXT_VIEW(app.text_view), 14);
  gtk_text_view_set_right_margin(GTK_TEXT_VIEW(app.text_view), 14);
  gtk_text_view_set_top_margin(GTK_TEXT_VIEW(app.text_view), 10);
  app.buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(app.text_view));
  gtk_text_buffer_set_text(
      app.buffer,
      "FeatherOS AI Assistant (SmolLM2-135M + SmolVLM-256M)\n"
      "Ask below, or use /run <task> or /agent <goal> for step-approved automation. "
      "(Esc to close)\n",
      -1);
  load_chat_history(&app);
  gtk_container_add(GTK_CONTAINER(scroll), app.text_view);

  /* Input bar */
  GtkWidget *inp_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_widget_set_margin_start(inp_box, 12);
  gtk_widget_set_margin_end(inp_box, 12);
  gtk_widget_set_margin_bottom(inp_box, 6);
  gtk_box_pack_start(GTK_BOX(vbox), inp_box, FALSE, FALSE, 0);

  app.entry = gtk_entry_new();
  gtk_entry_set_placeholder_text(
      GTK_ENTRY(app.entry),
      "Ask Feather AI (e.g. 'Explain Linux zRAM' or 'show disk space')...");
  g_signal_connect(app.entry, "activate", G_CALLBACK(on_send), &app);
  gtk_box_pack_start(GTK_BOX(inp_box), app.entry, TRUE, TRUE, 0);

  app.send_btn = gtk_button_new_with_label("Ask");
  gtk_style_context_add_class(gtk_widget_get_style_context(app.send_btn),
                              "send-btn");
  g_signal_connect(app.send_btn, "clicked", G_CALLBACK(on_send), &app);
  gtk_box_pack_start(GTK_BOX(inp_box), app.send_btn, FALSE, FALSE, 0);

  /* Status bar */
  app.status_lbl = gtk_label_new("Ready  •  featherd (/run/feather/ai.sock)");
  gtk_widget_set_halign(app.status_lbl, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(app.status_lbl),
                              "status-bar");
  gtk_box_pack_start(GTK_BOX(vbox), app.status_lbl, FALSE, FALSE, 0);

  gtk_widget_show_all(app.window);
  gtk_widget_grab_focus(app.entry);
  gtk_main();
  return 0;
}
