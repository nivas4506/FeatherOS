/*
 * feather-store - FeatherOS Linux Software Center (GTK3/Wayland)
 *
 * Categorized open-source app store with live Installed/Available status,
 * Launch button for installed apps, and 1-click apk install/remove.
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>
#include "feather-theme.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  const char *name;
  const char *pkg;
  const char *exec_cmd;
  const char *category;
  const char *desc;
} AppItem;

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

static const AppItem CATALOG[] = {
    {"Web Browser (Epiphany)", "epiphany", "epiphany", "Internet",
     "Modern Wayland web browser (WebKitGTK)"},
    {"AbiWord", "abiword", "abiword", "Office",
     "Lightweight open-source word processor"},
    {"Gnumeric", "gnumeric", "gnumeric", "Office",
     "Fast open-source spreadsheet editor"},
    {"Document Viewer (Evince)", "evince", "evince", "Office",
     "PDF & document viewer"},
    {"Code Editor (Geany)", "geany", "geany", "Development",
     "Fast Linux code editor & lightweight IDE"},
    {"Neovim", "neovim", "foot -T Neovim nvim", "Development",
     "Modern extensible Vim editor"},
    {"Python 3", "python3", "foot -T Python python3", "Development",
     "Python 3 interpreter & scripting runtime"},
    {"MPV Media Player", "mpv", "mpv --player-operation-mode=pseudo-gui", "Media",
     "High-performance video & audio player"},
    {"GIMP", "gimp", "gimp", "Media",
     "GNU Image Manipulation Program"},
    {"Inkscape", "inkscape", "inkscape", "Media",
     "Vector graphics editor"},
    {"VLC Media Player", "vlc", "vlc", "Media",
     "Full-featured multimedia player"},
    {"System Monitor", "xfce4-taskmanager", "xfce4-taskmanager", "System",
     "Graphical CPU/RAM & process manager"},
    {"Transmission", "transmission-gtk", "transmission-gtk", "Internet",
     "Lightweight BitTorrent client"},
};

static int is_pkg_installed(const char *pkg) {
  char cmd[256];
  snprintf(cmd, sizeof(cmd), "apk info -e '%s' >/dev/null 2>&1", pkg);
  return system(cmd) == 0;
}

static void append_log(StoreApp *app, const char *txt) {
  GtkTextIter end;
  gtk_text_buffer_get_end_iter(app->log_buf, &end);
  gtk_text_buffer_insert(app->log_buf, &end, txt, -1);
  GtkTextMark *m = gtk_text_buffer_create_mark(app->log_buf, NULL, &end, FALSE);
  gtk_text_view_scroll_to_mark(GTK_TEXT_VIEW(app->log_view), m, 0.0, FALSE, 0.0,
                               1.0);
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
    gtk_label_set_text(GTK_LABEL(u->app->status_lbl),
                       "Ready  •  Alpine Linux 3.21 Repositories");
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

static void on_open_net(GtkWidget *w, gpointer data) {
  (void)w;
  (void)data;
  (void)system("/usr/bin/feather-net >/dev/null 2>&1 &");
}

static void run_apk_cmd(StoreApp *app, const char *status, const char *cmd) {
  if (app->busy)
    return;
  if (system("ip route show default 2>/dev/null | grep -q default") != 0) {
    gtk_label_set_text(
        GTK_LABEL(app->status_lbl),
        "Offline: no default route. Click 'Network' to renew DHCP or connect Wi-Fi.");
    append_log(app,
               "\n[Offline] No network route detected. Open Network Manager to connect.\n");
    return;
  }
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
  char *cmd = g_strdup_printf(
      "if [ \"$(id -u)\" -eq 0 ]; then (/usr/bin/feather-snapshot create pre-install >/dev/null 2>&1 || true); apk add --no-cache '%s' 2>&1; "
      "else /usr/bin/feather-auth sh -c '/usr/bin/feather-snapshot create pre-install >/dev/null 2>&1 || true; apk add --no-cache \"%s\"' 2>&1; fi",
      pkg, pkg);
  char *st = g_strdup_printf("Installing %s...", pkg);
  run_apk_cmd(app, st, cmd);
  g_free(cmd);
  g_free(st);
}

static void on_remove_pkg(GtkWidget *w, gpointer data) {
  StoreApp *app = (StoreApp *)g_object_get_data(G_OBJECT(w), "app");
  const char *pkg = (const char *)data;
  char *cmd = g_strdup_printf(
      "if [ \"$(id -u)\" -eq 0 ]; then apk del '%s' 2>&1; else /usr/bin/feather-auth apk del '%s' 2>&1; fi",
      pkg, pkg);
  char *st = g_strdup_printf("Removing %s...", pkg);
  run_apk_cmd(app, st, cmd);
  g_free(cmd);
  g_free(st);
}

static void on_launch_pkg(GtkWidget *w, gpointer data) {
  (void)w;
  const char *exec_cmd = (const char *)data;
  char full[512];
  snprintf(full, sizeof(full), "%s >/dev/null 2>&1 &", exec_cmd);
  (void)system(full);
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
  char *cmd = g_strdup_printf(
      "if [ \"$(id -u)\" -eq 0 ]; then (/usr/bin/feather-snapshot create pre-install >/dev/null 2>&1 || true); apk add --no-cache '%s' 2>&1; "
      "else /usr/bin/feather-auth sh -c '/usr/bin/feather-snapshot create pre-install >/dev/null 2>&1 || true; apk add --no-cache \"%s\"' 2>&1; fi",
      pkg, pkg);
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

static GtkWidget *build_category_page(StoreApp *app, const char *cat_filter) {
  GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER,
                                 GTK_POLICY_AUTOMATIC);

  GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
  gtk_container_set_border_width(GTK_CONTAINER(box), 12);
  gtk_container_add(GTK_CONTAINER(scroll), box);

  size_t count = sizeof(CATALOG) / sizeof(CATALOG[0]);
  for (size_t i = 0; i < count; i++) {
    if (cat_filter && strcmp(CATALOG[i].category, cat_filter) != 0)
      continue;

    int installed = is_pkg_installed(CATALOG[i].pkg);

    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_style_context_add_class(gtk_widget_get_style_context(row), "row-card");
    gtk_box_pack_start(GTK_BOX(box), row, FALSE, FALSE, 0);

    GtkWidget *info = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_box_pack_start(GTK_BOX(row), info, TRUE, TRUE, 0);

    GtkWidget *title_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(info), title_row, FALSE, FALSE, 0);

    GtkWidget *nm = gtk_label_new(CATALOG[i].name);
    gtk_widget_set_halign(nm, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(nm), "app-name");
    gtk_box_pack_start(GTK_BOX(title_row), nm, FALSE, FALSE, 0);

    GtkWidget *badge = gtk_label_new(installed ? "Installed" : CATALOG[i].category);
    gtk_style_context_add_class(gtk_widget_get_style_context(badge),
                                installed ? "badge-inst" : "badge-cat");
    gtk_box_pack_start(GTK_BOX(title_row), badge, FALSE, FALSE, 0);

    GtkWidget *ds = gtk_label_new(CATALOG[i].desc);
    gtk_widget_set_halign(ds, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(ds), "app-desc");
    gtk_box_pack_start(GTK_BOX(info), ds, FALSE, FALSE, 0);

    if (installed) {
      GtkWidget *bl = gtk_button_new_with_label("Open");
      gtk_style_context_add_class(gtk_widget_get_style_context(bl), "btn-open");
      g_signal_connect(bl, "clicked", G_CALLBACK(on_launch_pkg),
                       (gpointer)CATALOG[i].exec_cmd);
      gtk_box_pack_end(GTK_BOX(row), bl, FALSE, FALSE, 0);
    }

    GtkWidget *br = gtk_button_new_with_label("Remove");
    gtk_style_context_add_class(gtk_widget_get_style_context(br), "btn-rem");
    g_object_set_data(G_OBJECT(br), "app", app);
    g_signal_connect(br, "clicked", G_CALLBACK(on_remove_pkg),
                     (gpointer)CATALOG[i].pkg);
    gtk_box_pack_end(GTK_BOX(row), br, FALSE, FALSE, 0);

    GtkWidget *bi = gtk_button_new_with_label(installed ? "Reinstall" : "Install");
    gtk_style_context_add_class(gtk_widget_get_style_context(bi), "btn-inst");
    g_object_set_data(G_OBJECT(bi), "app", app);
    g_signal_connect(bi, "clicked", G_CALLBACK(on_install_pkg),
                     (gpointer)CATALOG[i].pkg);
    gtk_box_pack_end(GTK_BOX(row), bi, FALSE, FALSE, 0);
  }
  return scroll;
}

static void on_install_bundle(GtkWidget *w, gpointer data) {
  StoreApp *app = (StoreApp *)g_object_get_data(G_OBJECT(w), "app");
  const char *pkgs = (const char *)data;
  char *cmd = g_strdup_printf(
      "if [ \"$(id -u)\" -eq 0 ]; then (/usr/bin/feather-snapshot create pre-install >/dev/null 2>&1 || true); apk add --no-cache %s 2>&1; "
      "else /usr/bin/feather-auth sh -c '/usr/bin/feather-snapshot create pre-install >/dev/null 2>&1 || true; apk add --no-cache %s' 2>&1; fi",
      pkgs, pkgs);
  char *st = g_strdup_printf("Installing bundle (%s)...", pkgs);
  run_apk_cmd(app, st, cmd);
  g_free(cmd);
  g_free(st);
}

static GtkWidget *build_profiles_page(StoreApp *app) {
  GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
  gtk_container_set_border_width(GTK_CONTAINER(box), 14);

  const struct {
    const char *title;
    const char *desc;
    const char *pkgs;
  } bundles[] = {
      {"Essential Desktop Pack",
       "GNOME Web Browser (epiphany) + PDF Viewer (evince) + Media Player (mpv)",
       "epiphany evince mpv"},
      {"Developer Workstation Pack",
       "Git, GCC toolchain, Python 3, Neovim, and tmux",
       "git gcc musl-dev python3 neovim tmux"},
      {"Media & Creative Pack",
       "GIMP image editor, VLC media player, and Ristretto",
       "gimp vlc ristretto"},
  };

  for (size_t i = 0; i < sizeof(bundles) / sizeof(bundles[0]); i++) {
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_style_context_add_class(gtk_widget_get_style_context(row), "row-card");
    gtk_box_pack_start(GTK_BOX(box), row, FALSE, FALSE, 0);

    GtkWidget *info = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget *t = gtk_label_new(bundles[i].title);
    gtk_widget_set_halign(t, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(t), "app-name");
    GtkWidget *d = gtk_label_new(bundles[i].desc);
    gtk_widget_set_halign(d, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(d), "app-desc");
    gtk_box_pack_start(GTK_BOX(info), t, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(info), d, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), info, TRUE, TRUE, 0);

    GtkWidget *b = gtk_button_new_with_label("Install Pack");
    gtk_style_context_add_class(gtk_widget_get_style_context(b), "btn-inst");
    g_object_set_data(G_OBJECT(b), "app", app);
    g_signal_connect(b, "clicked", G_CALLBACK(on_install_bundle),
                     (gpointer)bundles[i].pkgs);
    gtk_box_pack_start(GTK_BOX(row), b, FALSE, FALSE, 0);
  }
  return box;
}

static void apply_css(void) {
  const char *css =
      ".hdr { padding: 12px 16px; border-bottom: 1px solid rgba(148, 163, 184, 0.14); }"
      ".title { font-size: 16px; font-weight: bold; color: #7cc4ff; }"
      "notebook header { background-color: #0b101d; border-bottom: 1px solid rgba(148, 163, 184, 0.14); }"
      "notebook tab { padding: 7px 14px; color: #94a3b8; }"
      "notebook tab:checked { color: #ffffff; border-bottom: 2px solid #3b82f6; }"
      ".row-card { background-color: #11192c; border: 1px solid rgba(148, 163, 184, 0.16); border-radius: 10px; padding: 10px 14px; }"
      ".app-name { font-size: 13px; font-weight: bold; color: #f8fafc; }"
      ".app-desc { font-size: 11px; color: #94a3b8; }"
      ".badge-inst { background-color: rgba(34, 197, 94, 0.16); color: #4ade80; border: 1px solid rgba(34, 197, 94, 0.35); border-radius: 999px; padding: 1px 8px; font-size: 10px; font-weight: bold; }"
      ".badge-cat { background-color: rgba(56, 189, 248, 0.14); color: #7cc4ff; border-radius: 999px; padding: 1px 8px; font-size: 10px; }"
      ".btn-inst { background-image: none; background-color: #2563eb; color: #ffffff; border: 1px solid #3b82f6; border-radius: 7px; padding: 5px 12px; font-weight: bold; }"
      ".btn-inst:hover { background-color: #1d4ed8; }"
      ".btn-open { background-image: none; background-color: #16a34a; color: #ffffff; border: none; border-radius: 7px; padding: 5px 12px; font-weight: bold; }"
      ".btn-rem { background-image: none; background-color: #2a1a24; color: #fda4af; border: 1px solid #7f293f; border-radius: 7px; padding: 5px 10px; }";

  feather_apply_theme(css);
}

int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  apply_css();

  StoreApp app;
  memset(&app, 0, sizeof(app));

  app.window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(app.window), "Software");
  gtk_window_set_default_size(GTK_WINDOW(app.window), 780, 560);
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

  GtkWidget *t = gtk_label_new("Software");
  gtk_style_context_add_class(gtk_widget_get_style_context(t), "title");
  gtk_box_pack_start(GTK_BOX(hdr), t, FALSE, FALSE, 4);

  app.search_entry = gtk_entry_new();
  gtk_entry_set_placeholder_text(
      GTK_ENTRY(app.search_entry),
      "Search or install package (e.g. gimp, vlc, python3)...");
  gtk_entry_set_icon_from_icon_name(GTK_ENTRY(app.search_entry),
                                    GTK_ENTRY_ICON_SECONDARY,
                                    "edit-clear-symbolic");
  g_signal_connect(app.search_entry, "icon-press",
                   G_CALLBACK(on_clear_search), &app);
  g_signal_connect(app.search_entry, "activate", G_CALLBACK(on_search_install),
                   &app);
  gtk_box_pack_start(GTK_BOX(hdr), app.search_entry, TRUE, TRUE, 4);

  GtkWidget *b_search = gtk_button_new_with_label("Search");
  g_signal_connect(b_search, "clicked", G_CALLBACK(on_search_install), &app);
  gtk_box_pack_start(GTK_BOX(hdr), b_search, FALSE, FALSE, 0);

  GtkWidget *b_add = gtk_button_new_with_label("Install");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_add), "btn-inst");
  g_signal_connect(b_add, "clicked", G_CALLBACK(on_direct_install), &app);
  gtk_box_pack_start(GTK_BOX(hdr), b_add, FALSE, FALSE, 0);

  GtkWidget *b_net = gtk_button_new_with_label("Network");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_net), "act-btn");
  g_signal_connect(b_net, "clicked", G_CALLBACK(on_open_net), NULL);
  gtk_box_pack_start(GTK_BOX(hdr), b_net, FALSE, FALSE, 0);

  /* Categorized Linux Software Notebook */
  GtkWidget *notebook = gtk_notebook_new();
  gtk_box_pack_start(GTK_BOX(vbox), notebook, TRUE, TRUE, 0);

  const struct {
    const char *tab;
    const char *filter;
  } tabs[] = {
      {"All Apps", NULL},    {"Internet", "Internet"},
      {"Office", "Office"},  {"Development", "Development"},
      {"Media", "Media"},    {"System", "System"},
  };
  for (size_t i = 0; i < sizeof(tabs) / sizeof(tabs[0]); i++) {
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook),
                             build_category_page(&app, tabs[i].filter),
                             gtk_label_new(tabs[i].tab));
  }
  gtk_notebook_append_page(GTK_NOTEBOOK(notebook), build_profiles_page(&app),
                           gtk_label_new("Profiles"));

  /* Live apk output log */
  GtkWidget *log_scroll = gtk_scrolled_window_new(NULL, NULL);
  gtk_widget_set_size_request(log_scroll, -1, 110);
  gtk_box_pack_start(GTK_BOX(vbox), log_scroll, FALSE, FALSE, 0);

  app.log_view = gtk_text_view_new();
  gtk_text_view_set_editable(GTK_TEXT_VIEW(app.log_view), FALSE);
  app.log_buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(app.log_view));
  gtk_text_buffer_set_text(
      app.log_buf,
      "Select a category above or search any Alpine Linux package.\n", -1);
  gtk_container_add(GTK_CONTAINER(log_scroll), app.log_view);

  app.status_lbl =
      gtk_label_new("Ready  •  Alpine Linux 3.21 Repositories");
  gtk_widget_set_halign(app.status_lbl, GTK_ALIGN_START);
  gtk_widget_set_margin_start(app.status_lbl, 12);
  gtk_widget_set_margin_bottom(app.status_lbl, 6);
  gtk_box_pack_start(GTK_BOX(vbox), app.status_lbl, FALSE, FALSE, 2);

  gtk_widget_show_all(app.window);
  gtk_main();
  return 0;
}
