/*
 * feather-welcome - FeatherOS First-Boot Welcome & Quick Tour (GTK3/Wayland)
 *
 * Linux-distro style welcome screen shown on first login:
 *   - Displays FeatherOS 0.4 version, kernel, and AI Core status
 *   - 4-card quick launch grid (Install FeatherOS, AI & Settings, Software, Feather AI)
 *   - Keyboard shortcuts reference strip
 *   - Persistent "Show on startup" checkbox (~/.config/featheros/no-welcome)
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/utsname.h>
#include <unistd.h>

static void run_bg(const char *cmd) { (void)system(cmd); }

static void get_flag_path(char *buf, size_t sz) {
  const char *home = getenv("HOME");
  if (!home || !home[0])
    home = "/root";
  snprintf(buf, sz, "%s/.config/featheros/no-welcome", home);
}

static void on_launch_clicked(GtkWidget *w, gpointer data) {
  (void)w;
  const char *cmd = (const char *)data;
  run_bg(cmd);
}

static void on_startup_toggled(GtkToggleButton *btn, gpointer data) {
  (void)data;
  char flag[512];
  get_flag_path(flag, sizeof(flag));
  if (gtk_toggle_button_get_active(btn)) {
    unlink(flag);
  } else {
    const char *home = getenv("HOME");
    if (!home || !home[0])
      home = "/root";
    char mkdir_cmd[512];
    snprintf(mkdir_cmd, sizeof(mkdir_cmd), "mkdir -p '%s/.config/featheros'",
             home);
    (void)system(mkdir_cmd);
    FILE *f = fopen(flag, "w");
    if (f) {
      fputs("1\n", f);
      fclose(f);
    }
  }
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
      "window { background-color: #0e1320; color: #e6edf7; font-family: 'DejaVu Sans', sans-serif; }"
      ".hero { background-color: #141d34; border: 1px solid #283a66; border-radius: 12px; padding: 18px; }"
      ".hero-title { font-size: 22px; font-weight: bold; color: #ffffff; }"
      ".hero-sub { font-size: 13px; color: #8ec5ff; }"
      ".sys-pill { font-family: 'JetBrains Mono', 'DejaVu Sans Mono', monospace; font-size: 11px; color: #b7c8e8; margin-top: 6px; }"
      ".tile-btn { background-image: none; background-color: #151c30; border: 1px solid #263456; border-radius: 10px; padding: 14px; color: #e6edf7; }"
      ".tile-btn:hover { background-color: #1e2a48; border-color: #4f7cff; }"
      ".tile-title { font-size: 14px; font-weight: bold; color: #ffffff; }"
      ".tile-desc { font-size: 11px; color: #9db0d4; }"
      ".tips-box { background-color: #111829; border: 1px solid #222e4d; border-radius: 8px; padding: 10px 14px; font-size: 12px; color: #b9c8e6; }"
      ".close-btn { background-image: none; background-color: #2563eb; color: #ffffff; border: 1px solid #3b82f6; border-radius: 8px; padding: 8px 18px; font-weight: bold; }"
      ".close-btn:hover { background-color: #1d4ed8; }";

  GtkCssProvider *p = gtk_css_provider_new();
  gtk_css_provider_load_from_data(p, css, -1, NULL);
  gtk_style_context_add_provider_for_screen(
      gdk_screen_get_default(), GTK_STYLE_PROVIDER(p),
      GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  g_object_unref(p);
}

static GtkWidget *make_tile(const char *icon_name, const char *title,
                            const char *desc, const char *cmd) {
  GtkWidget *btn = gtk_button_new();
  gtk_style_context_add_class(gtk_widget_get_style_context(btn), "tile-btn");

  GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
  gtk_container_add(GTK_CONTAINER(btn), row);

  GtkWidget *img =
      gtk_image_new_from_icon_name(icon_name, GTK_ICON_SIZE_DIALOG);
  gtk_box_pack_start(GTK_BOX(row), img, FALSE, FALSE, 0);

  GtkWidget *col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
  gtk_box_pack_start(GTK_BOX(row), col, TRUE, TRUE, 0);

  GtkWidget *t = gtk_label_new(title);
  gtk_widget_set_halign(t, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(t), "tile-title");
  gtk_box_pack_start(GTK_BOX(col), t, FALSE, FALSE, 0);

  GtkWidget *d = gtk_label_new(desc);
  gtk_widget_set_halign(d, GTK_ALIGN_START);
  gtk_label_set_line_wrap(GTK_LABEL(d), TRUE);
  gtk_style_context_add_class(gtk_widget_get_style_context(d), "tile-desc");
  gtk_box_pack_start(GTK_BOX(col), d, FALSE, FALSE, 0);

  g_signal_connect(btn, "clicked", G_CALLBACK(on_launch_clicked),
                   (gpointer)cmd);
  return btn;
}

int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  apply_css();

  GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(win), "Welcome to FeatherOS 0.4");
  gtk_window_set_default_size(GTK_WINDOW(win), 720, 480);
  gtk_window_set_position(GTK_WINDOW(win), GTK_WIN_POS_CENTER);
  g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
  g_signal_connect(win, "key-press-event", G_CALLBACK(on_key_press), NULL);

  GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
  gtk_container_set_border_width(GTK_CONTAINER(root), 20);
  gtk_container_add(GTK_CONTAINER(win), root);

  /* Hero Banner */
  GtkWidget *hero = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
  gtk_style_context_add_class(gtk_widget_get_style_context(hero), "hero");
  gtk_box_pack_start(GTK_BOX(root), hero, FALSE, FALSE, 0);

  GtkWidget *htitle = gtk_label_new("Welcome to FeatherOS 0.4");
  gtk_widget_set_halign(htitle, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(htitle),
                              "hero-title");
  gtk_box_pack_start(GTK_BOX(hero), htitle, FALSE, FALSE, 0);

  GtkWidget *hsub = gtk_label_new(
      "Featherweight AI-Native Wayland Linux • SquashFS + Persistent OverlayFS");
  gtk_widget_set_halign(hsub, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(hsub), "hero-sub");
  gtk_box_pack_start(GTK_BOX(hero), hsub, FALSE, FALSE, 0);

  struct utsname u;
  uname(&u);
  const char *ai_state =
      (access("/run/feather/ai.sock", F_OK) == 0) ? "Online" : "Standby";
  char sys_buf[256];
  snprintf(sys_buf, sizeof(sys_buf),
           "Kernel: %s %s (%s)   •   featherd AI Core: %s", u.sysname,
           u.release, u.machine, ai_state);
  GtkWidget *hpill = gtk_label_new(sys_buf);
  gtk_widget_set_halign(hpill, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(hpill), "sys-pill");
  gtk_box_pack_start(GTK_BOX(hero), hpill, FALSE, FALSE, 0);

  /* 4-Card Quick Action Grid */
  GtkWidget *grid = gtk_grid_new();
  gtk_grid_set_row_spacing(GTK_GRID(grid), 12);
  gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
  gtk_grid_set_row_homogeneous(GTK_GRID(grid), TRUE);
  gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
  gtk_box_pack_start(GTK_BOX(root), grid, TRUE, TRUE, 0);

  gtk_grid_attach(
      GTK_GRID(grid),
      make_tile("drive-harddisk", "Install FeatherOS",
                "Install FeatherOS v0.4 + GRUB onto a local hard drive.",
                "/usr/bin/feather-install-gui >/dev/null 2>&1 &"),
      0, 0, 1, 1);

  gtk_grid_attach(
      GTK_GRID(grid),
      make_tile("preferences-system", "AI Models & Settings",
                "Download SLM/VLM models, adjust display, wallpaper & users.",
                "/usr/bin/feather-settings >/dev/null 2>&1 &"),
      1, 0, 1, 1);

  gtk_grid_attach(
      GTK_GRID(grid),
      make_tile("system-software-install", "Software Center",
                "Browse and install Linux apps by category with 1 click.",
                "/usr/bin/feather-store >/dev/null 2>&1 &"),
      0, 1, 1, 1);

  gtk_grid_attach(
      GTK_GRID(grid),
      make_tile("utilities-terminal", "Feather AI Assistant",
                "Ask local SLM/VLM models or inspect your live screen.",
                "/usr/bin/feather-assistant >/dev/null 2>&1 &"),
      1, 1, 1, 1);

  /* Shortcuts strip */
  GtkWidget *tips = gtk_label_new(
      "Shortcuts:   Super+D = Apps Menu   •   Super+Enter = Terminal   •   Super+A = Feather AI   •   Print = Screenshot");
  gtk_widget_set_halign(tips, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(tips), "tips-box");
  gtk_box_pack_start(GTK_BOX(root), tips, FALSE, FALSE, 0);

  /* Footer */
  GtkWidget *foot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
  gtk_box_pack_start(GTK_BOX(root), foot, FALSE, FALSE, 0);

  char flag[512];
  get_flag_path(flag, sizeof(flag));
  GtkWidget *chk = gtk_check_button_new_with_label("Show Welcome on startup");
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(chk),
                               access(flag, F_OK) != 0);
  g_signal_connect(chk, "toggled", G_CALLBACK(on_startup_toggled), NULL);
  gtk_box_pack_start(GTK_BOX(foot), chk, FALSE, FALSE, 0);

  GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
  gtk_box_pack_start(GTK_BOX(foot), spacer, TRUE, TRUE, 0);

  GtkWidget *close_btn = gtk_button_new_with_label("Get Started");
  gtk_style_context_add_class(gtk_widget_get_style_context(close_btn),
                              "close-btn");
  g_signal_connect(close_btn, "clicked", G_CALLBACK(gtk_main_quit), NULL);
  gtk_box_pack_start(GTK_BOX(foot), close_btn, FALSE, FALSE, 0);

  gtk_widget_show_all(win);
  gtk_main();
  return 0;
}
