/*
 * feather-apps - FeatherOS Linux-Style Application Launcher (GTK3/Wayland)
 *
 * Reads desktop entries from /usr/share/applications/ dynamically and presents a classic
 * Linux desktop menu (like Whisker / GNOME / KDE):
 *   - Left category sidebar (All Apps, AI & Internet, Office, Development, Media, System)
 *   - Live search bar (Esc to clear or close)
 *   - Icon grid with 48x48 Papirus-Dark icons + descriptions
 *   - Bottom distro bar (feather@featheros • FeatherOS 0.4 + Settings / Lock / Power)
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <ctype.h>
#include <dirent.h>
#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>
#include "feather-theme.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define DESKTOP_DIR "/usr/share/applications"

typedef enum {
  CAT_ALL = 0,
  CAT_AI_NET,
  CAT_OFFICE,
  CAT_DEV,
  CAT_MEDIA,
  CAT_SYSTEM
} AppCategory;

typedef struct {
  char *name;
  char *comment;
  char *exec;
  char *icon;
  AppCategory cat;
} DesktopApp;

typedef struct {
  GtkWidget *window;
  GtkWidget *search_entry;
  GtkWidget *flow_box;
  GPtrArray *apps;
  AppCategory active_cat;
} LauncherState;

static AppCategory classify_categories(const char *cats, const char *name) {
  if (name && (strcasestr(name, "Feather AI") || strcasestr(name, "AI Dashboard")))
    return CAT_AI_NET;
  if (!cats)
    return CAT_SYSTEM;
  if (strcasestr(cats, "Network") || strcasestr(cats, "WebBrowser"))
    return CAT_AI_NET;
  if (strcasestr(cats, "Office") || strcasestr(cats, "TextEditor") ||
      strcasestr(cats, "Calculator") || strcasestr(cats, "Utility")) {
    if (strcasestr(cats, "Graphics") || strcasestr(cats, "AudioVideo"))
      return CAT_MEDIA;
    if (name && (strcasestr(name, "Text Editor") || strcasestr(name, "Calculator") ||
                 strcasestr(name, "Word") || strcasestr(name, "Spreadsheet") ||
                 strcasestr(name, "PDF") || strcasestr(name, "Clipboard")))
      return CAT_OFFICE;
  }
  if (strcasestr(cats, "Development") || strcasestr(cats, "IDE") ||
      strcasestr(cats, "TerminalEmulator"))
    return CAT_DEV;
  if (strcasestr(cats, "Graphics") || strcasestr(cats, "AudioVideo") ||
      strcasestr(cats, "Audio") || strcasestr(cats, "Video") ||
      strcasestr(cats, "Photography"))
    return CAT_MEDIA;
  if (strcasestr(cats, "System") || strcasestr(cats, "Settings") ||
      strcasestr(cats, "PackageManager") || strcasestr(cats, "FileManager"))
    return CAT_SYSTEM;
  return CAT_OFFICE;
}

static void clean_exec_field(const char *raw, char *out, size_t out_sz) {
  size_t j = 0;
  for (size_t i = 0; raw[i] && j + 1 < out_sz; i++) {
    if (raw[i] == '%' && raw[i + 1] != '\0') {
      i++;
      continue;
    }
    out[j++] = raw[i];
  }
  while (j > 0 && isspace((unsigned char)out[j - 1]))
    j--;
  out[j] = '\0';
}

static void load_desktop_apps(GPtrArray *apps) {
  DIR *d = opendir(DESKTOP_DIR);
  if (!d)
    return;

  struct dirent *ent;
  while ((ent = readdir(d)) != NULL) {
    size_t len = strlen(ent->d_name);
    if (len < 9 || strcmp(ent->d_name + len - 8, ".desktop") != 0)
      continue;

    char path[512];
    snprintf(path, sizeof(path), "%s/%s", DESKTOP_DIR, ent->d_name);
    FILE *f = fopen(path, "r");
    if (!f)
      continue;

    char line[1024];
    int in_entry = 0;
    int hidden = 0;
    char name[256] = {0};
    char comment[512] = {0};
    char exec_cmd[512] = {0};
    char icon[256] = {0};
    char cats[512] = {0};

    while (fgets(line, sizeof(line), f)) {
      line[strcspn(line, "\r\n")] = '\0';
      if (line[0] == '[') {
        in_entry = (strcmp(line, "[Desktop Entry]") == 0);
        continue;
      }
      if (!in_entry)
        continue;

      if (strcmp(line, "NoDisplay=true") == 0 ||
          strcmp(line, "Hidden=true") == 0) {
        hidden = 1;
      } else if (strncmp(line, "Name=", 5) == 0 && !name[0]) {
        snprintf(name, sizeof(name), "%.*s", (int)(sizeof(name) - 1), line + 5);
      } else if (strncmp(line, "Comment=", 8) == 0 && !comment[0]) {
        snprintf(comment, sizeof(comment), "%.*s", (int)(sizeof(comment) - 1), line + 8);
      } else if (strncmp(line, "Exec=", 5) == 0 && !exec_cmd[0]) {
        clean_exec_field(line + 5, exec_cmd, sizeof(exec_cmd));
      } else if (strncmp(line, "Icon=", 5) == 0 && !icon[0]) {
        snprintf(icon, sizeof(icon), "%.*s", (int)(sizeof(icon) - 1), line + 5);
      } else if (strncmp(line, "Categories=", 11) == 0 && !cats[0]) {
        snprintf(cats, sizeof(cats), "%.*s", (int)(sizeof(cats) - 1), line + 11);
      }
    }
    fclose(f);

    if (hidden || !name[0] || !exec_cmd[0])
      continue;

    DesktopApp *app = g_new0(DesktopApp, 1);
    app->name = g_strdup(name);
    app->comment = g_strdup(comment[0] ? comment : "Linux Application");
    app->exec = g_strdup(exec_cmd);
    app->icon = g_strdup(icon[0] ? icon : "application-x-executable");
    app->cat = classify_categories(cats, name);
    g_ptr_array_add(apps, app);
  }
  closedir(d);
}

static gint compare_apps(gconstpointer a, gconstpointer b) {
  const DesktopApp *da = *(const DesktopApp *const *)a;
  const DesktopApp *db = *(const DesktopApp *const *)b;
  return g_ascii_strcasecmp(da->name, db->name);
}

static void launch_and_exit(const char *cmd) {
  char full[1024];
  snprintf(full, sizeof(full), "%s >/dev/null 2>&1 &", cmd);
  (void)system(full);
  gtk_main_quit();
}

static void on_tile_clicked(GtkWidget *w, gpointer data) {
  (void)w;
  DesktopApp *app = (DesktopApp *)data;
  launch_and_exit(app->exec);
}

static void on_quick_cmd(GtkWidget *w, gpointer data) {
  (void)w;
  launch_and_exit((const char *)data);
}

static void on_dyn_cmd(GtkWidget *w, gpointer data) {
  (void)data;
  const char *cmd = (const char *)g_object_get_data(G_OBJECT(w), "dyn-cmd");
  if (cmd && cmd[0])
    launch_and_exit(cmd);
}

static GtkWidget *make_icon_widget(const char *icon_name);

static void add_special_tile(LauncherState *st, const char *icon_name,
                             const char *title, const char *tip,
                             const char *cmd) {
  GtkWidget *btn = gtk_button_new();
  gtk_style_context_add_class(gtk_widget_get_style_context(btn), "app-tile");
  gtk_widget_set_size_request(btn, 134, 96);
  gtk_widget_set_tooltip_text(btn, tip);
  g_object_set_data_full(G_OBJECT(btn), "dyn-cmd", g_strdup(cmd), g_free);
  g_signal_connect(btn, "clicked", G_CALLBACK(on_dyn_cmd), NULL);

  GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
  gtk_widget_set_halign(vbox, GTK_ALIGN_CENTER);
  gtk_widget_set_valign(vbox, GTK_ALIGN_CENTER);

  GtkWidget *img = make_icon_widget(icon_name);
  GtkWidget *lbl = gtk_label_new(title);
  gtk_label_set_line_wrap(GTK_LABEL(lbl), TRUE);
  gtk_label_set_max_width_chars(GTK_LABEL(lbl), 16);
  gtk_label_set_justify(GTK_LABEL(lbl), GTK_JUSTIFY_CENTER);
  gtk_style_context_add_class(gtk_widget_get_style_context(lbl), "tile-lbl");

  gtk_box_pack_start(GTK_BOX(vbox), img, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(vbox), lbl, FALSE, FALSE, 0);
  gtk_container_add(GTK_CONTAINER(btn), vbox);
  gtk_container_add(GTK_CONTAINER(st->flow_box), btn);
}

static GtkWidget *make_icon_widget(const char *icon_name) {
  GtkIconTheme *theme = gtk_icon_theme_get_default();
  GdkPixbuf *pb = NULL;

  if (icon_name && icon_name[0] == '/' && access(icon_name, R_OK) == 0) {
    pb = gdk_pixbuf_new_from_file_at_scale(icon_name, 42, 42, TRUE, NULL);
  } else if (icon_name && icon_name[0]) {
    pb = gtk_icon_theme_load_icon(theme, icon_name, 42,
                                  GTK_ICON_LOOKUP_FORCE_SIZE, NULL);
  }
  if (!pb) {
    pb = gtk_icon_theme_load_icon(theme, "application-x-executable", 42,
                                  GTK_ICON_LOOKUP_FORCE_SIZE, NULL);
  }
  if (pb) {
    GtkWidget *img = gtk_image_new_from_pixbuf(pb);
    g_object_unref(pb);
    return img;
  }
  return gtk_image_new_from_icon_name("application-x-executable",
                                      GTK_ICON_SIZE_DIALOG);
}

static void populate_grid(LauncherState *st) {
  GList *children = gtk_container_get_children(GTK_CONTAINER(st->flow_box));
  for (GList *l = children; l != NULL; l = l->next) {
    gtk_widget_destroy(GTK_WIDGET(l->data));
  }
  g_list_free(children);

  const char *q = gtk_entry_get_text(GTK_ENTRY(st->search_entry));
  gboolean has_q = (q && q[0] != '\0');
  int shown = 0;

  if (has_q && q[0] == '>' && q[1] != '\0') {
    const char *raw = q + 1;
    while (*raw == ' ') raw++;
    gchar *quoted = g_shell_quote(raw);
    char term_cmd[1024];
    snprintf(term_cmd, sizeof(term_cmd),
             "foot -T 'FeatherOS Command' sh -c %s", quoted);
    g_free(quoted);
    add_special_tile(st, "utilities-terminal", raw, "Run command in Terminal",
                     term_cmd);
    shown++;
  } else if (has_q && q[0] == '?' && q[1] != '\0') {
    const char *raw = q + 1;
    while (*raw == ' ') raw++;
    gchar *quoted = g_shell_quote(raw);
    char ai_cmd[1024];
    snprintf(ai_cmd, sizeof(ai_cmd),
             "foot -T 'Feather AI' sh -c \"feather-ai %s; echo ''; printf 'Press Enter...'; read _\"",
             quoted);
    g_free(quoted);
    add_special_tile(st, "system-search", raw, "Ask Feather AI (featherd)",
                     ai_cmd);
    shown++;
  } else if (has_q && q[0] == '=' && q[1] != '\0') {
    const char *expr = q + 1;
    while (*expr == ' ') expr++;
    /* Evaluate numeric expression safely (digits, operators, parens, spaces) */
    gboolean safe = TRUE;
    for (const char *p = expr; *p; p++) {
      if (!isdigit((unsigned char)*p) && !strchr("+-*/().% ", *p)) {
        safe = FALSE;
        break;
      }
    }
    if (safe && expr[0]) {
      char calc_cmd[512];
      snprintf(calc_cmd, sizeof(calc_cmd),
               "awk 'BEGIN { printf \"%%g\", (%s) }' 2>/dev/null", expr);
      FILE *fp = popen(calc_cmd, "r");
      char res[128] = {0};
      if (fp) {
        if (fgets(res, sizeof(res), fp)) {
          char lbl[160], cp[256];
          snprintf(lbl, sizeof(lbl), "= %s", res);
          snprintf(cp, sizeof(cp), "printf '%%s' '%s' | wl-copy", res);
          add_special_tile(st, "accessories-calculator", lbl,
                           "Click to copy result to clipboard", cp);
          shown++;
        }
        pclose(fp);
      }
    }
  }

  for (guint i = 0; i < st->apps->len; i++) {
    if (has_q && (q[0] == '>' || q[0] == '?' || q[0] == '='))
      break;
    DesktopApp *app = g_ptr_array_index(st->apps, i);
    if (!has_q && st->active_cat != CAT_ALL && app->cat != st->active_cat)
      continue;
    if (has_q && !strcasestr(app->name, q) && !strcasestr(app->comment, q))
      continue;
    shown++;

    GtkWidget *btn = gtk_button_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(btn), "app-tile");
    gtk_widget_set_size_request(btn, 134, 96);
    gtk_widget_set_tooltip_text(btn, app->comment);
    g_signal_connect(btn, "clicked", G_CALLBACK(on_tile_clicked), app);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_halign(vbox, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(vbox, GTK_ALIGN_CENTER);

    GtkWidget *img = make_icon_widget(app->icon);
    GtkWidget *lbl = gtk_label_new(app->name);
    gtk_label_set_line_wrap(GTK_LABEL(lbl), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(lbl), 15);
    gtk_label_set_justify(GTK_LABEL(lbl), GTK_JUSTIFY_CENTER);
    gtk_style_context_add_class(gtk_widget_get_style_context(lbl), "tile-lbl");

    gtk_box_pack_start(GTK_BOX(vbox), img, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), lbl, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(btn), vbox);
    gtk_container_add(GTK_CONTAINER(st->flow_box), btn);
  }
  if (has_q && q[0] != '>' && q[0] != '?' && q[0] != '=' && strlen(q) >= 2) {
    gchar *pat = g_strdup_printf("*%s*", q);
    gchar *qpat = g_shell_quote(pat);
    char fcmd[512];
    snprintf(fcmd, sizeof(fcmd),
             "find /root/persistent \"$HOME\" -maxdepth 2 -iname %s 2>/dev/null | head -n 4",
             qpat);
    g_free(pat);
    g_free(qpat);
    FILE *fp = popen(fcmd, "r");
    if (fp) {
      char fpath[512];
      while (fgets(fpath, sizeof(fpath), fp)) {
        size_t flen = strlen(fpath);
        while (flen > 0 && (fpath[flen - 1] == '\n' || fpath[flen - 1] == '\r'))
          fpath[--flen] = '\0';
        if (!fpath[0])
          continue;
        const char *base = strrchr(fpath, '/');
        base = base ? base + 1 : fpath;
        gchar *qpath = g_shell_quote(fpath);
        char open_cmd[640];
        snprintf(open_cmd, sizeof(open_cmd),
                 "sh -c 'if [ -d %s ]; then thunar %s; else mousepad %s; fi'",
                 qpath, qpath, qpath);
        g_free(qpath);
        add_special_tile(st, "text-x-generic", base, fpath, open_cmd);
        shown++;
      }
      pclose(fp);
    }
  }
  if (shown == 0) {
    GtkWidget *empty = gtk_label_new(
        "No matching applications — press Esc to clear search");
    gtk_style_context_add_class(gtk_widget_get_style_context(empty), "sub-lbl");
    gtk_widget_set_margin_top(empty, 36);
    gtk_container_add(GTK_CONTAINER(st->flow_box), empty);
  }
  gtk_widget_show_all(st->flow_box);
}

static void on_search_changed(GtkEditable *ed, gpointer data) {
  (void)ed;
  populate_grid((LauncherState *)data);
}

static void on_cat_selected(GtkListBox *box, GtkListBoxRow *row, gpointer data) {
  (void)box;
  if (!row)
    return;
  LauncherState *st = (LauncherState *)data;
  st->active_cat = (AppCategory)GPOINTER_TO_INT(
      g_object_get_data(G_OBJECT(row), "cat"));
  populate_grid(st);
}

static void on_clear_search(GtkEntry *entry, GtkEntryIconPosition pos,
                            GdkEvent *ev, gpointer data) {
  (void)pos;
  (void)ev;
  (void)data;
  gtk_entry_set_text(entry, "");
}

static gboolean on_key_press(GtkWidget *w, GdkEventKey *ev, gpointer data) {
  (void)w;
  LauncherState *st = (LauncherState *)data;
  if (ev->keyval == GDK_KEY_Escape) {
    const char *txt = gtk_entry_get_text(GTK_ENTRY(st->search_entry));
    if (txt && txt[0]) {
      gtk_entry_set_text(GTK_ENTRY(st->search_entry), "");
    } else {
      gtk_main_quit();
    }
    return TRUE;
  }
  return FALSE;
}

static void apply_css(void) {
  const char *css =
      "window { border: 1px solid rgba(124, 196, 255, 0.24); border-radius: 14px; }"
      ".top-search { padding: 12px 14px; border-bottom: 1px solid rgba(148, 163, 184, 0.14); }"
      ".pin-bar { padding: 8px 14px; background-color: rgba(15, 23, 42, 0.65); border-bottom: 1px solid rgba(148, 163, 184, 0.12); }"
      ".pin-btn { background-image: none; background-color: rgba(37, 99, 235, 0.16); color: #e2e8f0; border: 1px solid rgba(124, 196, 255, 0.22); border-radius: 8px; padding: 5px 10px; font-size: 11px; font-weight: bold; }"
      ".pin-btn:hover { background-color: rgba(37, 99, 235, 0.36); color: #ffffff; }"
      ".cat-list { background-color: #0b101d; border-right: 1px solid rgba(148, 163, 184, 0.14); min-width: 170px; }"
      ".cat-list row { padding: 10px 14px; color: #94a3b8; font-size: 12px; }"
      ".cat-list row:selected { background-color: #1d4ed8; color: #ffffff; font-weight: bold; }"
      ".app-tile { background-image: none; background-color: rgba(255, 255, 255, 0.03); border: 1px solid transparent; border-radius: 10px; padding: 8px 6px; }"
      ".app-tile:hover { background-color: rgba(56, 189, 248, 0.15); border-color: rgba(56, 189, 248, 0.35); }"
      ".tile-lbl { font-size: 12px; color: #f1f5f9; }"
      ".bottom-bar { background-color: #0a0f1c; border-top: 1px solid rgba(148, 163, 184, 0.14); padding: 8px 14px; }"
      ".user-lbl { font-size: 12px; color: #94a3b8; font-weight: bold; }"
      ".sys-btn { background-image: none; background-color: #162038; color: #dbe7fa; border: 1px solid rgba(124, 196, 255, 0.2); border-radius: 7px; padding: 4px 10px; font-size: 11px; }"
      ".sys-btn:hover { background-color: #23355b; color: #ffffff; }";

  feather_apply_theme(css);
}

int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  apply_css();

  LauncherState st;
  memset(&st, 0, sizeof(st));
  st.apps = g_ptr_array_new();
  st.active_cat = CAT_ALL;
  load_desktop_apps(st.apps);
  g_ptr_array_sort(st.apps, compare_apps);

  st.window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(st.window), "Applications");
  gtk_window_set_decorated(GTK_WINDOW(st.window), FALSE);
  gtk_window_set_default_size(GTK_WINDOW(st.window), 780, 520);
  gtk_window_set_position(GTK_WINDOW(st.window), GTK_WIN_POS_CENTER);
  g_signal_connect(st.window, "destroy", G_CALLBACK(gtk_main_quit), NULL);
  g_signal_connect(st.window, "key-press-event", G_CALLBACK(on_key_press), &st);

  GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
  gtk_container_add(GTK_CONTAINER(st.window), root);

  /* Search bar */
  GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_style_context_add_class(gtk_widget_get_style_context(top), "top-search");
  gtk_box_pack_start(GTK_BOX(root), top, FALSE, FALSE, 0);

  st.search_entry = gtk_entry_new();
  gtk_entry_set_placeholder_text(
      GTK_ENTRY(st.search_entry),
      "Search apps & files... (> cmd, ? ask AI, = math, Esc close)");
  gtk_entry_set_icon_from_icon_name(GTK_ENTRY(st.search_entry),
                                    GTK_ENTRY_ICON_PRIMARY,
                                    "system-search-symbolic");
  gtk_entry_set_icon_from_icon_name(GTK_ENTRY(st.search_entry),
                                    GTK_ENTRY_ICON_SECONDARY,
                                    "edit-clear-symbolic");
  g_signal_connect(st.search_entry, "icon-press", G_CALLBACK(on_clear_search),
                   &st);
  g_signal_connect(st.search_entry, "changed", G_CALLBACK(on_search_changed),
                   &st);
  gtk_box_pack_start(GTK_BOX(top), st.search_entry, TRUE, TRUE, 0);

  /* Pinned Quick-Launch Strip (Start Menu style) */
  GtkWidget *pins = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_style_context_add_class(gtk_widget_get_style_context(pins), "pin-bar");
  gtk_box_pack_start(GTK_BOX(root), pins, FALSE, FALSE, 0);
  const struct {
    const char *label;
    const char *cmd;
  } pinned[] = {
      {"🌐 Web", "WEBKIT_DISABLE_DMABUF_RENDERER=1 WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1 GSK_RENDERER=cairo epiphany >/var/log/browser.log 2>&1 || netsurf"},
      {"📁 Files", "thunar"},
      {">_ Terminal", "foot"},
      {"✦ AI Overlay", "/usr/bin/feather-hud"},
      {"📦 Software", "/usr/bin/feather-store"},
      {"⌨ Shortcuts", "/usr/bin/feather-settings --shortcuts"},
  };
  for (size_t i = 0; i < sizeof(pinned) / sizeof(pinned[0]); i++) {
    GtkWidget *pb = gtk_button_new_with_label(pinned[i].label);
    gtk_style_context_add_class(gtk_widget_get_style_context(pb), "pin-btn");
    g_signal_connect(pb, "clicked", G_CALLBACK(on_quick_cmd),
                     (gpointer)pinned[i].cmd);
    gtk_box_pack_start(GTK_BOX(pins), pb, TRUE, TRUE, 0);
  }

  /* Body: Categories sidebar + App Icon Grid */
  GtkWidget *body = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
  gtk_box_pack_start(GTK_BOX(root), body, TRUE, TRUE, 0);

  GtkWidget *cat_list = gtk_list_box_new();
  gtk_style_context_add_class(gtk_widget_get_style_context(cat_list),
                              "cat-list");
  const struct {
    const char *label;
    AppCategory cat;
  } cats[] = {
      {"All Applications", CAT_ALL}, {"AI & Internet", CAT_AI_NET},
      {"Office & Docs", CAT_OFFICE}, {"Development", CAT_DEV},
      {"Media & Graphics", CAT_MEDIA}, {"System", CAT_SYSTEM},
  };
  GtkListBoxRow *first_row = NULL;
  for (size_t i = 0; i < sizeof(cats) / sizeof(cats[0]); i++) {
    GtkWidget *r = gtk_list_box_row_new();
    GtkWidget *lbl = gtk_label_new(cats[i].label);
    gtk_widget_set_halign(lbl, GTK_ALIGN_START);
    gtk_container_add(GTK_CONTAINER(r), lbl);
    g_object_set_data(G_OBJECT(r), "cat", GINT_TO_POINTER(cats[i].cat));
    gtk_container_add(GTK_CONTAINER(cat_list), r);
    if (i == 0)
      first_row = GTK_LIST_BOX_ROW(r);
  }
  if (first_row)
    gtk_list_box_select_row(GTK_LIST_BOX(cat_list), first_row);
  g_signal_connect(cat_list, "row-selected", G_CALLBACK(on_cat_selected), &st);
  gtk_box_pack_start(GTK_BOX(body), cat_list, FALSE, FALSE, 0);

  GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                 GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_box_pack_start(GTK_BOX(body), scroll, TRUE, TRUE, 0);

  st.flow_box = gtk_flow_box_new();
  gtk_widget_set_valign(st.flow_box, GTK_ALIGN_START);
  gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(st.flow_box), 4);
  gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(st.flow_box), 3);
  gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(st.flow_box),
                                  GTK_SELECTION_NONE);
  gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(st.flow_box), 10);
  gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(st.flow_box), 10);
  gtk_container_set_border_width(GTK_CONTAINER(st.flow_box), 14);
  gtk_container_add(GTK_CONTAINER(scroll), st.flow_box);

  populate_grid(&st);

  /* Bottom Linux User & Power Bar */
  GtkWidget *bot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_style_context_add_class(gtk_widget_get_style_context(bot), "bottom-bar");
  gtk_box_pack_end(GTK_BOX(root), bot, FALSE, FALSE, 0);

  const char *u = getenv("USER");
  char ubuf[128];
  snprintf(ubuf, sizeof(ubuf), "%s@featheros  •  FeatherOS 1.0",
           (u && u[0]) ? u : "feather");
  GtkWidget *ulbl = gtk_label_new(ubuf);
  gtk_style_context_add_class(gtk_widget_get_style_context(ulbl), "user-lbl");
  gtk_box_pack_start(GTK_BOX(bot), ulbl, FALSE, FALSE, 4);

  GtkWidget *b_pow = gtk_button_new_with_label("Power");
  GtkWidget *b_lck = gtk_button_new_with_label("Lock");
  GtkWidget *b_set = gtk_button_new_with_label("Settings");
  GtkWidget *sbtns[] = {b_pow, b_lck, b_set};
  for (int i = 0; i < 3; i++)
    gtk_style_context_add_class(gtk_widget_get_style_context(sbtns[i]),
                                "sys-btn");

  g_signal_connect(b_set, "clicked", G_CALLBACK(on_quick_cmd),
                   "/usr/bin/feather-settings");
  g_signal_connect(
      b_lck, "clicked", G_CALLBACK(on_quick_cmd),
      "swaylock -f -c 0b0f1c -i /usr/share/feather/wallpaper.png");
  g_signal_connect(b_pow, "clicked", G_CALLBACK(on_quick_cmd),
                   "/usr/bin/feather-power");

  gtk_box_pack_end(GTK_BOX(bot), b_pow, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(bot), b_lck, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(bot), b_set, FALSE, FALSE, 0);

  gtk_widget_show_all(st.window);
  gtk_widget_grab_focus(st.search_entry);
  gtk_main();
  return 0;
}
