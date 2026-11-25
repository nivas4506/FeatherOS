/*
 * feather-store - FeatherOS Open-Source Software Center (GTK3/Wayland)
 *
 * Browse curated open-source Linux apps or search & install/remove any
 * Alpine Linux package via `apk` with live progress output.
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  GtkWidget *window;
  GtkWidget *search_entry;
  GtkWidget *log_view;
  GtkTextBuffer *log_buf;
  GtkWidget *status_lbl;
  gboolean busy;
} StoreApp;

typedef struct {
  StoreApp *app;
  char *cmd;
} StoreJob;

typedef struct {
  StoreApp *app;
  char *text;
  gboolean done;
} StoreUiUpdate;

typedef struct {
  const char *name;
  const char *pkg;
  const char *desc;
} AppItem;

static const AppItem CATALOG[] = {
    {"GNOME Web (Epiphany)", "epiphany", "Modern Wayland web browser (WebKitGTK)"},
    {"AbiWord", "abiword", "Lightweight open-source word processor"},
    {"Gnumeric", "gnumeric", "Fast open-source spreadsheet editor"},
    {"Evince", "evince", "PDF & document viewer"},
    {"Geany IDE", "geany", "Fast Linux code editor & lightweight IDE"},
    {"MPV Player", "mpv", "High-performance video & audio player"},
    {"Task Manager", "xfce4-taskmanager", "Graphical CPU/RAM & process manager"},
    {"GIMP", "gimp", "GNU Image Manipulation Program (install on demand)"},
    {"Inkscape", "inkscape", "Vector graphics editor (install on demand)"},
    {"VLC Media Player", "vlc", "Full-featured multimedia player (install on demand)"},
    {"Transmission", "transmission-gtk", "Lightweight BitTorrent client (install on demand)"},
    {"Neovim", "neovim", "Modern extensible Vim editor (install on demand)"},
};

static void append_log(StoreApp *app, const char *txt) {
  GtkTextIter end;
  gtk_text_buffer_get_end_iter(app->log_buf, &end);
  gtk_text_buffer_insert(app->log_buf, &end, txt, -1);
  GtkTextMark *m = gtk_text_buffer_create_mark(app->log_buf, NULL, &end, FALSE);
  gtk_text_view_scroll_to_mark(GTK_TEXT_VIEW(app->log_view), m, 0.0, FALSE, 0.0, 1.0);
  gtk_text_buffer_delete_mark(app->log_buf, m);
}

static gboolean on_ui_update(gpointer data) {
  StoreUiUpdate *u = (StoreUiUpdate *)data;
  if (u->text) {
    append_log(u->app, u->text);
    g_free(u->text);
  }
  if (u->done) {
    u->app->busy = FALSE;
    gtk_label_set_text(GTK_LABEL(u->app->status_lbl), "Ready  •  Alpine Linux 3.21 Repositories");
  }
  g_free(u);
  return G_SOURCE_REMOVE;
}

static gpointer store_worker(gpointer data) {
  StoreJob *job = (StoreJob *)data;
  FILE *fp = popen(job->cmd, "r");
  if (fp) {
    char buf[256];
    while (fgets(buf, sizeof(buf), fp)) {
      StoreUiUpdate *u = g_new0(StoreUiUpdate, 1);
      u->app = job->app;
      u->text = g_strdup(buf);
      g_idle_add(on_ui_update, u);
    }
    pclose(fp);
  }
  StoreUiUpdate *done = g_new0(StoreUiUpdate, 1);
  done->app = job->app;
  done->done = TRUE;
  g_idle_add(on_ui_update, done);
  g_free(job->cmd);
  g_free(job);
  return NULL;
}

static void run_apk_cmd(StoreApp *app, const char *status, const char *cmd) {
  if (app->busy)
    return;
  app->busy = TRUE;
  gtk_label_set_text(GTK_LABEL(app->status_lbl), status);
  char *hdr = g_strdup_printf("\n$ %s\n", cmd);
  append_log(app, hdr);
  g_free(hdr);

  StoreJob *job = g_new0(StoreJob, 1);
  job->app = app;
  job->cmd = g_strdup(cmd);
  g_thread_new("feather-store-worker", store_worker, job);
}

static void on_install_pkg(GtkWidget *w, gpointer data) {
  StoreApp *app = (StoreApp *)g_object_get_data(G_OBJECT(w), "app");
  const char *pkg = (const char *)data;
  char *cmd = g_strdup_printf("apk add --no-cache '%s' 2>&1", pkg);
  char *st = g_strdup_printf("Installing %s...", pkg);
  run_apk_cmd(app, st, cmd);
  g_free(cmd);
  g_free(st);
}

static void on_remove_pkg(GtkWidget *w, gpointer data) {
  StoreApp *app = (StoreApp *)g_object_get_data(G_OBJECT(w), "app");
  const char *pkg = (const char *)data;
  char *cmd = g_strdup_printf("apk del '%s' 2>&1", pkg);
  char *st = g_strdup_printf("Removing %s...", pkg);
  run_apk_cmd(app, st, cmd);
  g_free(cmd);
  g_free(st);
}

static void on_search_install(GtkWidget *w, gpointer data) {
  (void)w;
  StoreApp *app = (StoreApp *)data;
  const char *pkg = gtk_entry_get_text(GTK_ENTRY(app->search_entry));
  if (!pkg || !pkg[0])
    return;
  char *cmd = g_strdup_printf("apk search -v '%s' 2>&1 | head -n 30", pkg);
  run_apk_cmd(app, "Searching Alpine repositories...", cmd);
  g_free(cmd);
}

static void on_direct_install(GtkWidget *w, gpointer data) {
  (void)w;
  StoreApp *app = (StoreApp *)data;
  const char *pkg = gtk_entry_get_text(GTK_ENTRY(app->search_entry));
  if (!pkg || !pkg[0])
    return;
  char *cmd = g_strdup_printf("apk add --no-cache '%s' 2>&1", pkg);
  char *st = g_strdup_printf("Installing %s...", pkg);
  run_apk_cmd(app, st, cmd);
  g_free(cmd);
  g_free(st);
}

static void on_clear_search(GtkEntry *entry, GtkEntryIconPosition pos,
                            GdkEvent *ev, gpointer data) {
  (void)pos;
  (void)ev;
  StoreApp *app = (StoreApp *)data;
  gtk_entry_set_text(entry, "");
  gtk_widget_grab_focus(app->log_view);
}

static gboolean on_store_key_press(GtkWidget *w, GdkEventKey *ev,
                                   gpointer data) {
  (void)w;
  StoreApp *app = (StoreApp *)data;
  if (ev->keyval == GDK_KEY_Escape) {
    const char *txt = gtk_entry_get_text(GTK_ENTRY(app->search_entry));
    if (txt && txt[0]) {
      gtk_entry_set_text(GTK_ENTRY(app->search_entry), "");
    } else {
      gtk_main_quit();
    }
    return TRUE;
  }
  return FALSE;
}

static void apply_css(void) {
  const char *css =
      "window { background-color: #101524; color: #e6edf7; font-family: 'DejaVu Sans', sans-serif; }"
      ".hdr { padding: 12px 16px; border-bottom: 1px solid #24304d; }"
      ".title { font-size: 16px; font-weight: bold; color: #7cc4ff; }"
      ".row-card { background-color: #151c30; border: 1px solid #243152; border-radius: 8px; padding: 10px 14px; }"
      ".app-name { font-size: 13px; font-weight: bold; color: #f0f5ff; }"
      ".app-desc { font-size: 11px; color: #95a5c4; }"
      ".btn-inst { background-image: none; background-color: #2359a8; color: #ffffff; border: none; border-radius: 6px; padding: 5px 12px; font-weight: bold; }"
      ".btn-inst:hover { background-color: #2f72d4; }"
      ".btn-rem { background-image: none; background-color: #2a2030; color: #f0a8b0; border: 1px solid #593241; border-radius: 6px; padding: 5px 10px; }"
      "entry { background-color: #0b0f1b; color: #ffffff; border: 1px solid #32446e; border-radius: 6px; padding: 6px 10px; }"
      "textview, textview text { background-color: #0b0f1b; color: #c7d5f0; font-family: 'JetBrains Mono', monospace; font-size: 11px; }";

  GtkCssProvider *p = gtk_css_provider_new();
  gtk_css_provider_load_from_data(p, css, -1, NULL);
  gtk_style_context_add_provider_for_screen(
      gdk_screen_get_default(), GTK_STYLE_PROVIDER(p),
      GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  g_object_unref(p);
}

int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  apply_css();

  StoreApp app;
  memset(&app, 0, sizeof(app));

  app.window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(app.window), "FeatherOS Software Center");
  gtk_window_set_default_size(GTK_WINDOW(app.window), 760, 540);
  gtk_window_set_position(GTK_WINDOW(app.window), GTK_WIN_POS_CENTER);
  g_signal_connect(app.window, "destroy", G_CALLBACK(gtk_main_quit), NULL);
  g_signal_connect(app.window, "key-press-event",
                   G_CALLBACK(on_store_key_press), &app);

  GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
  gtk_container_add(GTK_CONTAINER(app.window), vbox);

  /* Header + Search */
  GtkWidget *hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_style_context_add_class(gtk_widget_get_style_context(hdr), "hdr");
  gtk_box_pack_start(GTK_BOX(vbox), hdr, FALSE, FALSE, 0);

  GtkWidget *t = gtk_label_new("FeatherOS Software Center");
  gtk_style_context_add_class(gtk_widget_get_style_context(t), "title");
  gtk_box_pack_start(GTK_BOX(hdr), t, FALSE, FALSE, 4);

  app.search_entry = gtk_entry_new();
  gtk_entry_set_placeholder_text(GTK_ENTRY(app.search_entry), "Package name (e.g. gimp, vlc, python3)...");
  gtk_entry_set_icon_from_icon_name(GTK_ENTRY(app.search_entry),
                                    GTK_ENTRY_ICON_SECONDARY,
                                    "edit-clear-symbolic");
  gtk_entry_set_icon_tooltip_text(GTK_ENTRY(app.search_entry),
                                  GTK_ENTRY_ICON_SECONDARY, "Clear search (Esc)");
  g_signal_connect(app.search_entry, "icon-press",
                   G_CALLBACK(on_clear_search), &app);
  g_signal_connect(app.search_entry, "activate", G_CALLBACK(on_search_install), &app);
  gtk_box_pack_start(GTK_BOX(hdr), app.search_entry, TRUE, TRUE, 4);

  GtkWidget *b_search = gtk_button_new_with_label("Search");
  g_signal_connect(b_search, "clicked", G_CALLBACK(on_search_install), &app);
  gtk_box_pack_start(GTK_BOX(hdr), b_search, FALSE, FALSE, 0);

  GtkWidget *b_add = gtk_button_new_with_label("Install");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_add), "btn-inst");
  g_signal_connect(b_add, "clicked", G_CALLBACK(on_direct_install), &app);
  gtk_box_pack_start(GTK_BOX(hdr), b_add, FALSE, FALSE, 0);

  /* Curated Catalog Scroll */
  GtkWidget *cat_scroll = gtk_scrolled_window_new(NULL, NULL);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(cat_scroll),
                                 GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_box_pack_start(GTK_BOX(vbox), cat_scroll, TRUE, TRUE, 8);

  GtkWidget *cat_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
  gtk_container_set_border_width(GTK_CONTAINER(cat_box), 12);
  gtk_container_add(GTK_CONTAINER(cat_scroll), cat_box);

  size_t count = sizeof(CATALOG) / sizeof(CATALOG[0]);
  for (size_t i = 0; i < count; i++) {
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_style_context_add_class(gtk_widget_get_style_context(row), "row-card");
    gtk_box_pack_start(GTK_BOX(cat_box), row, FALSE, FALSE, 0);

    GtkWidget *info = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_box_pack_start(GTK_BOX(row), info, TRUE, TRUE, 0);

    GtkWidget *nm = gtk_label_new(CATALOG[i].name);
    gtk_widget_set_halign(nm, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(nm), "app-name");
    gtk_box_pack_start(GTK_BOX(info), nm, FALSE, FALSE, 0);

    GtkWidget *ds = gtk_label_new(CATALOG[i].desc);
    gtk_widget_set_halign(ds, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(ds), "app-desc");
    gtk_box_pack_start(GTK_BOX(info), ds, FALSE, FALSE, 0);

    GtkWidget *bi = gtk_button_new_with_label("Install");
    gtk_style_context_add_class(gtk_widget_get_style_context(bi), "btn-inst");
    g_object_set_data(G_OBJECT(bi), "app", &app);
    g_signal_connect(bi, "clicked", G_CALLBACK(on_install_pkg),
                     (gpointer)CATALOG[i].pkg);
    gtk_box_pack_end(GTK_BOX(row), bi, FALSE, FALSE, 0);

    GtkWidget *br = gtk_button_new_with_label("Remove");
    gtk_style_context_add_class(gtk_widget_get_style_context(br), "btn-rem");
    g_object_set_data(G_OBJECT(br), "app", &app);
    g_signal_connect(br, "clicked", G_CALLBACK(on_remove_pkg),
                     (gpointer)CATALOG[i].pkg);
    gtk_box_pack_end(GTK_BOX(row), br, FALSE, FALSE, 0);
  }

  /* Live apk output log */
  GtkWidget *log_scroll = gtk_scrolled_window_new(NULL, NULL);
  gtk_widget_set_size_request(log_scroll, -1, 120);
  gtk_box_pack_start(GTK_BOX(vbox), log_scroll, FALSE, FALSE, 0);

  app.log_view = gtk_text_view_new();
  gtk_text_view_set_editable(GTK_TEXT_VIEW(app.log_view), FALSE);
  app.log_buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(app.log_view));
  gtk_text_buffer_set_text(app.log_buf, "Select any open-source app above or search Alpine Linux packages.\n", -1);
  gtk_container_add(GTK_CONTAINER(log_scroll), app.log_view);

  app.status_lbl = gtk_label_new("Ready  •  Alpine Linux 3.21 Repositories");
  gtk_widget_set_halign(app.status_lbl, GTK_ALIGN_START);
  gtk_widget_set_margin_start(app.status_lbl, 12);
  gtk_widget_set_margin_bottom(app.status_lbl, 6);
  gtk_box_pack_start(GTK_BOX(vbox), app.status_lbl, FALSE, FALSE, 2);

  gtk_widget_show_all(app.window);
  gtk_main();
  return 0;
}
