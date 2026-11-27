/*
 * feather-settings - FeatherOS Control Center (GTK3/Wayland)
 *
 * Tabbed Linux Settings app:
 *   - Appearance: Live wallpaper switcher (Midnight / Aurora / Obsidian)
 *   - Display:    Live resolution switcher via wlr-randr
 *   - AI & RAM:   Live featherd status, RAM/zRAM telemetry, Disk Installer trigger
 *   - About:      OS version, Kernel, Wayland Compositor, AI Core details
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/utsname.h>

static void run_bg(const char *cmd) {
  (void)system(cmd);
}

static void on_wallpaper_clicked(GtkWidget *w, gpointer data) {
  (void)w;
  const char *path = (const char *)data;
  char cmd[512];
  snprintf(cmd, sizeof(cmd),
           "pkill swaybg 2>/dev/null; swaybg -i '%s' -m fill >/dev/null 2>&1 & "
           "notify-send 'FeatherOS Appearance' 'Wallpaper updated' 2>/dev/null &",
           path);
  run_bg(cmd);
}

static void on_resolution_clicked(GtkWidget *w, gpointer data) {
  (void)w;
  const char *mode = (const char *)data;
  char cmd[512];
  snprintf(cmd, sizeof(cmd),
           "OUT=$(wlr-randr | awk '/^[^ ]/{print $1; exit}'); "
           "[ -n \"$OUT\" ] && wlr-randr --output \"$OUT\" --mode '%s' 2>/dev/null; "
           "notify-send 'FeatherOS Display' 'Resolution set to %s' 2>/dev/null &",
           mode, mode);
  run_bg(cmd);
}

static void on_open_installer(GtkWidget *w, gpointer data) {
  (void)w;
  (void)data;
  run_bg("foot -T 'FeatherOS Disk Installer' /usr/bin/feather-install >/dev/null 2>&1 &");
}

typedef struct {
  GtkWidget *user_combo;
  GtkWidget *pass_entry;
  GtkWidget *user_status;
  GtkWidget *net_lbl;
} SettingsState;

static void on_change_password(GtkWidget *w, gpointer data) {
  (void)w;
  SettingsState *st = (SettingsState *)data;
  const char *user = gtk_combo_box_get_active_id(GTK_COMBO_BOX(st->user_combo));
  const char *pass = gtk_entry_get_text(GTK_ENTRY(st->pass_entry));
  if (!user || !pass || !pass[0]) {
    gtk_label_set_text(GTK_LABEL(st->user_status), "Please enter a non-empty password.");
    return;
  }
  char cmd[512];
  snprintf(cmd, sizeof(cmd), "printf '%%s:%%s\\n' '%s' '%s' | chpasswd", user, pass);
  if (system(cmd) == 0) {
    gtk_entry_set_text(GTK_ENTRY(st->pass_entry), "");
    gtk_label_set_text(GTK_LABEL(st->user_status), "Password updated successfully.");
    run_bg("notify-send 'FeatherOS Users' 'Password updated' 2>/dev/null &");
  } else {
    gtk_label_set_text(GTK_LABEL(st->user_status), "Failed to update password.");
  }
}

static char *read_cmd_output(const char *cmd);

static void on_renew_dhcp(GtkWidget *w, gpointer data) {
  (void)w;
  SettingsState *st = (SettingsState *)data;
  run_bg("udhcpc -i eth0 -n -q >/dev/null 2>&1");
  char *net = read_cmd_output("ip -brief addr show 2>&1");
  gtk_label_set_text(GTK_LABEL(st->net_lbl), net);
  g_free(net);
}

static char *read_cmd_output(const char *cmd) {
  FILE *fp = popen(cmd, "r");
  if (!fp)
    return g_strdup("(unavailable)");
  GString *s = g_string_new("");
  char buf[256];
  while (fgets(buf, sizeof(buf), fp)) {
    g_string_append(s, buf);
  }
  pclose(fp);
  return g_string_free(s, FALSE);
}

static GtkWidget *make_section_label(const char *text) {
  GtkWidget *lbl = gtk_label_new(text);
  gtk_widget_set_halign(lbl, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(lbl), "sec-title");
  return lbl;
}

static void apply_css(void) {
  const char *css =
      "window { background-color: #101524; color: #e6edf7; font-family: 'DejaVu Sans', sans-serif; }"
      "stacksidebar list { background-color: #0b0f1b; border-right: 1px solid #222d4a; min-width: 160px; }"
      "stacksidebar row { padding: 10px 14px; color: #b9c7e2; }"
      "stacksidebar row:selected { background-color: #213763; color: #ffffff; font-weight: bold; }"
      ".sec-title { font-size: 16px; font-weight: bold; color: #7cc4ff; margin-bottom: 6px; }"
      ".card { background-color: #151c30; border: 1px solid #263456; border-radius: 8px; padding: 14px; }"
      ".act-btn { background-image: none; background-color: #1e2b4a; color: #e8f0ff; border: 1px solid #344875; border-radius: 7px; padding: 8px 14px; }"
      ".act-btn:hover { background-color: #2c4375; }"
      ".mono { font-family: 'JetBrains Mono', 'DejaVu Sans Mono', monospace; font-size: 12px; color: #c7d5f0; }";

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

  GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(win), "FeatherOS Settings");
  gtk_window_set_default_size(GTK_WINDOW(win), 660, 440);
  gtk_window_set_position(GTK_WINDOW(win), GTK_WIN_POS_CENTER);
  g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);

  GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
  gtk_container_add(GTK_CONTAINER(win), hbox);

  GtkWidget *stack = gtk_stack_new();
  gtk_stack_set_transition_type(GTK_STACK(stack),
                                GTK_STACK_TRANSITION_TYPE_CROSSFADE);
  GtkWidget *sidebar = gtk_stack_sidebar_new();
  gtk_stack_sidebar_set_stack(GTK_STACK_SIDEBAR(sidebar), GTK_STACK(stack));

  gtk_box_pack_start(GTK_BOX(hbox), sidebar, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(hbox), stack, TRUE, TRUE, 0);

  /* --- Tab 1: Appearance --- */
  GtkWidget *p_app = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width(GTK_CONTAINER(p_app), 20);
  gtk_box_pack_start(GTK_BOX(p_app), make_section_label("Appearance & Wallpaper"),
                     FALSE, FALSE, 0);
  GtkWidget *wp_desc = gtk_label_new(
      "Choose a FeatherOS desktop wallpaper (applies immediately):");
  gtk_widget_set_halign(wp_desc, GTK_ALIGN_START);
  gtk_box_pack_start(GTK_BOX(p_app), wp_desc, FALSE, FALSE, 0);

  GtkWidget *wp_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
  gtk_box_pack_start(GTK_BOX(p_app), wp_row, FALSE, FALSE, 4);

  const char *wp_names[] = {"Midnight Blue", "Aurora Teal", "Obsidian Slate"};
  const char *wp_paths[] = {"/usr/share/feather/wallpaper.png",
                            "/usr/share/feather/wallpaper-aurora.png",
                            "/usr/share/feather/wallpaper-obsidian.png"};
  for (int i = 0; i < 3; i++) {
    GtkWidget *b = gtk_button_new_with_label(wp_names[i]);
    gtk_style_context_add_class(gtk_widget_get_style_context(b), "act-btn");
    g_signal_connect(b, "clicked", G_CALLBACK(on_wallpaper_clicked),
                     (gpointer)wp_paths[i]);
    gtk_box_pack_start(GTK_BOX(wp_row), b, TRUE, TRUE, 0);
  }
  GtkWidget *theme_info = gtk_label_new(
      "Active Theme:  FeatherDark (labwc)  •  Papirus-Dark Icons  •  Adwaita Dark GTK3");
  gtk_widget_set_halign(theme_info, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(theme_info), "card");
  gtk_box_pack_start(GTK_BOX(p_app), theme_info, FALSE, FALSE, 8);
  gtk_stack_add_titled(GTK_STACK(stack), p_app, "appearance", "Appearance");

  /* --- Tab 2: Display --- */
  GtkWidget *p_disp = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width(GTK_CONTAINER(p_disp), 20);
  gtk_box_pack_start(GTK_BOX(p_disp), make_section_label("Display Resolution"),
                     FALSE, FALSE, 0);
  GtkWidget *d_desc = gtk_label_new(
      "Switch the live VirtIO-GPU Wayland output resolution via wlr-randr:");
  gtk_widget_set_halign(d_desc, GTK_ALIGN_START);
  gtk_box_pack_start(GTK_BOX(p_disp), d_desc, FALSE, FALSE, 0);

  GtkWidget *d_grid = gtk_grid_new();
  gtk_grid_set_row_spacing(GTK_GRID(d_grid), 10);
  gtk_grid_set_column_spacing(GTK_GRID(d_grid), 10);
  gtk_box_pack_start(GTK_BOX(p_disp), d_grid, FALSE, FALSE, 4);

  const char *modes[] = {"1024x768", "1280x720", "1280x800", "1440x900",
                         "1600x900", "1920x1080"};
  for (int i = 0; i < 6; i++) {
    GtkWidget *b = gtk_button_new_with_label(modes[i]);
    gtk_style_context_add_class(gtk_widget_get_style_context(b), "act-btn");
    g_signal_connect(b, "clicked", G_CALLBACK(on_resolution_clicked),
                     (gpointer)modes[i]);
    gtk_grid_attach(GTK_GRID(d_grid), b, i % 3, i / 3, 1, 1);
  }
  gtk_stack_add_titled(GTK_STACK(stack), p_disp, "display", "Display");

  /* --- Tab 3: AI & System --- */
  GtkWidget *p_ai = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width(GTK_CONTAINER(p_ai), 20);
  gtk_box_pack_start(GTK_BOX(p_ai), make_section_label("FeatherOS AI Core & Storage"),
                     FALSE, FALSE, 0);
  char *ai_status = read_cmd_output("/usr/bin/feather-ai status 2>&1");
  GtkWidget *ai_lbl = gtk_label_new(ai_status);
  gtk_widget_set_halign(ai_lbl, GTK_ALIGN_START);
  gtk_label_set_selectable(GTK_LABEL(ai_lbl), TRUE);
  gtk_style_context_add_class(gtk_widget_get_style_context(ai_lbl), "card");
  gtk_style_context_add_class(gtk_widget_get_style_context(ai_lbl), "mono");
  gtk_box_pack_start(GTK_BOX(p_ai), ai_lbl, FALSE, FALSE, 4);
  g_free(ai_status);

  GtkWidget *inst_btn =
      gtk_button_new_with_label("Launch FeatherOS Disk Installer (feather-install)");
  gtk_style_context_add_class(gtk_widget_get_style_context(inst_btn), "act-btn");
  g_signal_connect(inst_btn, "clicked", G_CALLBACK(on_open_installer), NULL);
  gtk_box_pack_start(GTK_BOX(p_ai), inst_btn, FALSE, FALSE, 4);
  gtk_stack_add_titled(GTK_STACK(stack), p_ai, "ai", "AI & Storage");

  /* --- Tab 4: Users & Password --- */
  SettingsState *st = g_new0(SettingsState, 1);
  GtkWidget *p_users = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
  gtk_container_set_border_width(GTK_CONTAINER(p_users), 20);
  gtk_box_pack_start(GTK_BOX(p_users), make_section_label("Users & Password"),
                     FALSE, FALSE, 0);

  st->user_combo = gtk_combo_box_text_new();
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(st->user_combo), "feather", "feather (Standard User)");
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(st->user_combo), "root", "root (Administrator)");
  gtk_combo_box_set_active_id(GTK_COMBO_BOX(st->user_combo), "feather");
  gtk_box_pack_start(GTK_BOX(p_users), st->user_combo, FALSE, FALSE, 0);

  st->pass_entry = gtk_entry_new();
  gtk_entry_set_visibility(GTK_ENTRY(st->pass_entry), FALSE);
  gtk_entry_set_placeholder_text(GTK_ENTRY(st->pass_entry), "New password...");
  gtk_box_pack_start(GTK_BOX(p_users), st->pass_entry, FALSE, FALSE, 0);

  GtkWidget *pw_btn = gtk_button_new_with_label("Update Password");
  gtk_style_context_add_class(gtk_widget_get_style_context(pw_btn), "act-btn");
  g_signal_connect(pw_btn, "clicked", G_CALLBACK(on_change_password), st);
  gtk_box_pack_start(GTK_BOX(p_users), pw_btn, FALSE, FALSE, 2);

  st->user_status = gtk_label_new("");
  gtk_widget_set_halign(st->user_status, GTK_ALIGN_START);
  gtk_box_pack_start(GTK_BOX(p_users), st->user_status, FALSE, FALSE, 2);
  gtk_stack_add_titled(GTK_STACK(stack), p_users, "users", "Users");

  /* --- Tab 5: Network --- */
  GtkWidget *p_net = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width(GTK_CONTAINER(p_net), 20);
  gtk_box_pack_start(GTK_BOX(p_net), make_section_label("Network Interfaces"),
                     FALSE, FALSE, 0);
  char *net_info = read_cmd_output("ip -brief addr show 2>&1");
  st->net_lbl = gtk_label_new(net_info);
  gtk_widget_set_halign(st->net_lbl, GTK_ALIGN_START);
  gtk_label_set_selectable(GTK_LABEL(st->net_lbl), TRUE);
  gtk_style_context_add_class(gtk_widget_get_style_context(st->net_lbl), "card");
  gtk_style_context_add_class(gtk_widget_get_style_context(st->net_lbl), "mono");
  gtk_box_pack_start(GTK_BOX(p_net), st->net_lbl, FALSE, FALSE, 4);
  g_free(net_info);

  GtkWidget *dhcp_btn = gtk_button_new_with_label("Renew DHCP Lease (eth0)");
  gtk_style_context_add_class(gtk_widget_get_style_context(dhcp_btn), "act-btn");
  g_signal_connect(dhcp_btn, "clicked", G_CALLBACK(on_renew_dhcp), st);
  gtk_box_pack_start(GTK_BOX(p_net), dhcp_btn, FALSE, FALSE, 4);
  gtk_stack_add_titled(GTK_STACK(stack), p_net, "network", "Network");

  /* --- Tab 6: About --- */
  GtkWidget *p_about = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width(GTK_CONTAINER(p_about), 20);
  gtk_box_pack_start(GTK_BOX(p_about), make_section_label("About FeatherOS"),
                     FALSE, FALSE, 0);

  struct utsname u;
  uname(&u);
  char about_buf[1024];
  snprintf(about_buf, sizeof(about_buf),
           "OS:          FeatherOS v0.4 (AI-Native Wayland Linux)\n"
           "Kernel:      %s %s (%s)\n"
           "Compositor:  labwc (wlroots Wayland) + waybar + wofi\n"
           "AI Engine:   featherd + llama.cpp (SmolLM2-135M + SmolVLM-256M)\n"
           "Base:        Alpine Linux 3.21 (musl libc) + LZ4 zRAM\n",
           u.sysname, u.release, u.machine);
  GtkWidget *about_lbl = gtk_label_new(about_buf);
  gtk_widget_set_halign(about_lbl, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(about_lbl), "card");
  gtk_style_context_add_class(gtk_widget_get_style_context(about_lbl), "mono");
  gtk_box_pack_start(GTK_BOX(p_about), about_lbl, FALSE, FALSE, 4);
  gtk_stack_add_titled(GTK_STACK(stack), p_about, "about", "About");

  gtk_widget_show_all(win);
  gtk_main();
  return 0;
}
