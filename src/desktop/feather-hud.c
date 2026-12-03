/*
 * feather-hud.c - FeatherOS v0.8 System-Wide Super+Space AI Overlay
 * Compact floating prompt bar with Ask, Clipboard, Screen Capture (SmolVLM),
 * and one-click escalation to full Feather AI Assistant.
 */
#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "feather-ui.h"

typedef struct {
  GtkWidget *win;
  GtkWidget *entry;
  GtkWidget *scroll;
  GtkTextBuffer *buf;
  GtkWidget *status;
  gboolean busy;
} HudApp;

typedef struct {
  HudApp *app;
  char *text;
  gboolean done;
} HudMsg;

static void hud_log_chat(const char *text) {
  if (!text || !text[0])
    return;
  const char *home = g_get_home_dir();
  char dir[512], path[576];
  snprintf(dir, sizeof(dir), "%s/.local/share/featheros/chats",
           home ? home : "/tmp");
  g_mkdir_with_parents(dir, 0755);
  snprintf(path, sizeof(path), "%s/session.log", dir);
  FILE *fp = fopen(path, "a");
  if (fp) {
    fputs(text, fp);
    fclose(fp);
  }
}

static gboolean on_ui_msg(gpointer data) {
  HudMsg *m = (HudMsg *)data;
  if (m->text && m->text[0]) {
    hud_log_chat(m->text);
    GtkTextIter end;
    gtk_text_buffer_get_end_iter(m->app->buf, &end);
    gtk_text_buffer_insert(m->app->buf, &end, m->text, -1);
    gtk_widget_show(m->app->scroll);
  }
  if (m->done) {
    m->app->busy = FALSE;
    gtk_label_set_text(GTK_LABEL(m->app->status),
                       "Done  •  Esc to close  •  Enter to ask again");
  }
  g_free(m->text);
  g_free(m);
  return FALSE;
}

typedef struct {
  HudApp *app;
  char *cmd;
} HudJob;

static gpointer hud_worker(gpointer data) {
  HudJob *job = (HudJob *)data;
  FILE *fp = popen(job->cmd, "r");
  if (fp) {
    char line[512];
    while (fgets(line, sizeof(line), fp)) {
      HudMsg *m = g_new0(HudMsg, 1);
      m->app = job->app;
      m->text = g_strdup(line);
      g_idle_add(on_ui_msg, m);
    }
    pclose(fp);
  } else {
    HudMsg *m = g_new0(HudMsg, 1);
    m->app = job->app;
    m->text = g_strdup("Error launching feather-ai.\n");
    g_idle_add(on_ui_msg, m);
  }
  HudMsg *fin = g_new0(HudMsg, 1);
  fin->app = job->app;
  fin->done = TRUE;
  g_idle_add(on_ui_msg, fin);
  g_free(job->cmd);
  g_free(job);
  return NULL;
}

static void run_hud_cmd(HudApp *app, const char *header, const char *cmd,
                        const char *status_msg) {
  if (app->busy)
    return;
  app->busy = TRUE;
  hud_log_chat(header);
  gtk_text_buffer_set_text(app->buf, header, -1);
  gtk_widget_show(app->scroll);
  gtk_window_resize(GTK_WINDOW(app->win), 660, 340);
  gtk_label_set_text(GTK_LABEL(app->status), status_msg);

  HudJob *job = g_new0(HudJob, 1);
  job->app = app;
  job->cmd = g_strdup(cmd);
  g_thread_new("hud-ai", hud_worker, job);
}

static void on_ask(GtkWidget *w, gpointer data) {
  (void)w;
  HudApp *app = (HudApp *)data;
  const char *q = gtk_entry_get_text(GTK_ENTRY(app->entry));
  if (!q || !q[0] || app->busy)
    return;
  gchar *qq = g_shell_quote(q);
  char *cmd = g_strdup_printf("/usr/bin/feather-ai ask %s 2>&1", qq);
  char *hdr = g_strdup_printf("▸ %s\n\n", q);
  g_free(qq);
  gtk_entry_set_text(GTK_ENTRY(app->entry), "");
  run_hud_cmd(app, hdr, cmd, "Thinking with local SLM...");
  g_free(cmd);
  g_free(hdr);
}

static void on_clipboard(GtkWidget *w, gpointer data) {
  (void)w;
  HudApp *app = (HudApp *)data;
  run_hud_cmd(
      app, "▸ Analyzing clipboard with Feather AI...\n\n",
      "sh -c 'CLIP=$(wl-paste -n 2>/dev/null | head -c 3000); "
      "if [ -z \"$CLIP\" ]; then echo \"Clipboard is empty.\"; "
      "else /usr/bin/feather-ai ask \"Explain or summarize this clipboard text: $CLIP\"; fi' 2>&1",
      "Reading Wayland clipboard...");
}

static void on_screen(GtkWidget *w, gpointer data) {
  (void)w;
  HudApp *app = (HudApp *)data;
  gtk_widget_hide(app->win);
  while (gtk_events_pending())
    gtk_main_iteration();
  g_usleep(180000);
  (void)system("grim /tmp/feather_hud_screen.png >/dev/null 2>&1");
  gtk_widget_show(app->win);
  run_hud_cmd(app, "▸ Inspecting screen with SmolVLM...\n\n",
              "/usr/bin/feather-ai inspect /tmp/feather_hud_screen.png 2>&1",
              "Running SmolVLM vision inference...");
}

static void on_full_chat(GtkWidget *w, gpointer data) {
  (void)w;
  (void)data;
  (void)system("/usr/bin/feather-assistant >/dev/null 2>&1 &");
  gtk_main_quit();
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

int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  const char *css =
      "window { border: 1px solid rgba(124, 196, 255, 0.35); border-radius: 12px; }"
      ".hud-entry { font-size: 15px; padding: 10px 14px; border-radius: 8px; }"
      ".hud-chip { background-image: none; background-color: #162038; color: #dbe7fa; "
      "border: 1px solid rgba(124, 196, 255, 0.22); border-radius: 7px; padding: 6px 10px; font-size: 12px; }"
      ".hud-chip:hover { background-color: #23355b; color: #ffffff; }";
  feather_apply_theme(css);

  HudApp app;
  memset(&app, 0, sizeof(app));

  app.win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(app.win), "Feather AI HUD");
  gtk_window_set_decorated(GTK_WINDOW(app.win), FALSE);
  gtk_window_set_keep_above(GTK_WINDOW(app.win), TRUE);
  gtk_window_set_default_size(GTK_WINDOW(app.win), 660, 118);
  gtk_window_set_position(GTK_WINDOW(app.win), GTK_WIN_POS_CENTER);
  g_signal_connect(app.win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
  g_signal_connect(app.win, "key-press-event", G_CALLBACK(on_key_press), &app);

  GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
  gtk_container_set_border_width(GTK_CONTAINER(root), 14);
  gtk_container_add(GTK_CONTAINER(app.win), root);

  GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_box_pack_start(GTK_BOX(root), top, FALSE, FALSE, 0);

  app.entry = gtk_entry_new();
  gtk_style_context_add_class(gtk_widget_get_style_context(app.entry), "hud-entry");
  gtk_entry_set_placeholder_text(
      GTK_ENTRY(app.entry), "✦ Ask Feather AI anything... (Enter to send, Esc to close)");
  g_signal_connect(app.entry, "activate", G_CALLBACK(on_ask), &app);
  gtk_box_pack_start(GTK_BOX(top), app.entry, TRUE, TRUE, 0);

  GtkWidget *b_ask = gtk_button_new_with_label("Ask");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_ask), "primary-btn");
  g_signal_connect(b_ask, "clicked", G_CALLBACK(on_ask), &app);
  gtk_box_pack_start(GTK_BOX(top), b_ask, FALSE, FALSE, 0);

  GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_box_pack_start(GTK_BOX(root), bar, FALSE, FALSE, 0);

  GtkWidget *b_clip = gtk_button_new_with_label("Ask Clipboard");
  GtkWidget *b_scr = gtk_button_new_with_label("Inspect Screen");
  GtkWidget *b_full = gtk_button_new_with_label("Open Full Chat");
  GtkWidget *chips[] = {b_clip, b_scr, b_full};
  for (int i = 0; i < 3; i++)
    gtk_style_context_add_class(gtk_widget_get_style_context(chips[i]), "hud-chip");
  g_signal_connect(b_clip, "clicked", G_CALLBACK(on_clipboard), &app);
  g_signal_connect(b_scr, "clicked", G_CALLBACK(on_screen), &app);
  g_signal_connect(b_full, "clicked", G_CALLBACK(on_full_chat), &app);
  gtk_box_pack_start(GTK_BOX(bar), b_clip, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(bar), b_scr, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(bar), b_full, FALSE, FALSE, 0);

  app.status = gtk_label_new("Super+Space AI Overlay  •  Ready");
  gtk_widget_set_halign(app.status, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(app.status), "dim-label");
  gtk_box_pack_start(GTK_BOX(bar), app.status, TRUE, TRUE, 6);

  app.scroll = gtk_scrolled_window_new(NULL, NULL);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(app.scroll),
                                 GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
  GtkWidget *tv = gtk_text_view_new();
  gtk_text_view_set_editable(GTK_TEXT_VIEW(tv), FALSE);
  gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(tv), GTK_WRAP_WORD_CHAR);
  app.buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv));
  gtk_container_add(GTK_CONTAINER(app.scroll), tv);
  gtk_box_pack_start(GTK_BOX(root), app.scroll, TRUE, TRUE, 0);

  gtk_widget_show_all(app.win);
  gtk_widget_hide(app.scroll);
  gtk_widget_grab_focus(app.entry);
  gtk_main();
  return 0;
}
