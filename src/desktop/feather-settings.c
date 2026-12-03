/*
 * feather-settings - FeatherOS Control Center (GTK3/Wayland)
 *
 * Tabbed Linux Settings app:
 *   - Appearance: Live wallpaper switcher (Midnight / Aurora / Obsidian)
 *   - Display:    Live resolution switcher via wlr-randr
 *   - AI & RAM:   Live featherd status, RAM/zRAM telemetry, Disk Installer
 * trigger
 *   - About:      OS version, Kernel, Wayland Compositor, AI Core details
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "feather-theme.h"
#include <dirent.h>
#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <unistd.h>

static void run_bg(const char *cmd) { (void)system(cmd); }

static void on_wallpaper_clicked(GtkWidget *w, gpointer data) {
  (void)w;
  const char *path = (const char *)data;
  char cmd[512];
  snprintf(
      cmd, sizeof(cmd),
      "pkill swaybg 2>/dev/null; swaybg -i '%s' -m fill >/dev/null 2>&1 & "
      "notify-send 'FeatherOS Appearance' 'Wallpaper updated' 2>/dev/null &",
      path);
  run_bg(cmd);
}

static void on_resolution_clicked(GtkWidget *w, gpointer data) {
  (void)w;
  const char *mode = (const char *)data;
  char cmd[512];
  snprintf(
      cmd, sizeof(cmd),
      "OUT=$(wlr-randr | awk '/^[^ ]/{print $1; exit}'); "
      "[ -n \"$OUT\" ] && wlr-randr --output \"$OUT\" --mode '%s' 2>/dev/null; "
      "notify-send 'FeatherOS Display' 'Resolution set to %s' 2>/dev/null &",
      mode, mode);
  run_bg(cmd);
}

static void on_open_installer(GtkWidget *w, gpointer data) {
  (void)w;
  (void)data;
  run_bg("/usr/bin/feather-install-gui >/dev/null 2>&1 &");
}

typedef struct {
  GtkWidget *user_combo;
  GtkWidget *pass_entry;
  GtkWidget *user_status;
  GtkWidget *net_lbl;
  GtkWidget *models_box;
  GtkWidget *model_status_lbl;
  GtkWidget *snap_combo;
  GtkWidget *snap_status_lbl;
  GtkWidget *bt_lbl;
  gboolean downloading;
} SettingsState;

typedef struct {
  const char *name;
  const char *desc;
  const char *filename;
  const char *url;
} ModelEntry;

static const ModelEntry kCatalogModels[] = {
    {"SmolLM2-135M-Instruct (Q4_K_M, ~105 MB)",
     "Ultra-fast resident SLM for shell commands and instant Q&A",
     "SmolLM2-135M-Instruct-Q4_K_M.gguf",
     "https://huggingface.co/bartowski/SmolLM2-135M-Instruct-GGUF/resolve/main/"
     "SmolLM2-135M-Instruct-Q4_K_M.gguf"},
    {"SmolLM2-360M-Instruct (Q4_K_M, ~271 MB)",
     "Balanced compact SLM for reasoning, summaries, and code",
     "SmolLM2-360M-Instruct-Q4_K_M.gguf",
     "https://huggingface.co/bartowski/SmolLM2-360M-Instruct-GGUF/resolve/main/"
     "SmolLM2-360M-Instruct-Q4_K_M.gguf"},
    {"Qwen2.5-0.5B-Instruct (Q4_K_M, ~398 MB)",
     "High-accuracy 0.5B SLM for multilingual chat and scripting",
     "Qwen2.5-0.5B-Instruct-Q4_K_M.gguf",
     "https://huggingface.co/Qwen/Qwen2.5-0.5B-Instruct-GGUF/resolve/main/"
     "qwen2.5-0.5b-instruct-q4_k_m.gguf"},
    {"SmolVLM-256M-Instruct (Q8_0, ~275 MB)",
     "Lightweight Vision-Language Model for screen inspection",
     "SmolVLM-256M-Instruct-Q8_0.gguf",
     "https://huggingface.co/ggml-org/SmolVLM-256M-Instruct-GGUF/resolve/main/"
     "SmolVLM-256M-Instruct-Q8_0.gguf"},
};

static void refresh_installed_models(SettingsState *st);

static void on_delete_model(GtkWidget *w, gpointer data) {
  SettingsState *st = (SettingsState *)data;
  const char *path = (const char *)g_object_get_data(G_OBJECT(w), "model-path");
  if (path && unlink(path) == 0) {
    gtk_label_set_text(GTK_LABEL(st->model_status_lbl), "Model removed.");
  } else {
    gtk_label_set_text(GTK_LABEL(st->model_status_lbl),
                       "Failed to remove model.");
  }
  refresh_installed_models(st);
}

static void refresh_installed_models(SettingsState *st) {
  GList *children = gtk_container_get_children(GTK_CONTAINER(st->models_box));
  for (GList *l = children; l != NULL; l = l->next)
    gtk_widget_destroy(GTK_WIDGET(l->data));
  g_list_free(children);

  int found = 0;
  DIR *d = opendir("/usr/share/feather/models");
  if (d) {
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
      size_t len = strlen(ent->d_name);
      if (len < 6 || strcmp(ent->d_name + len - 5, ".gguf") != 0)
        continue;
      char full[512];
      snprintf(full, sizeof(full), "/usr/share/feather/models/%s", ent->d_name);
      struct stat sb;
      double mb =
          (stat(full, &sb) == 0) ? (double)sb.st_size / (1024.0 * 1024.0) : 0.0;

      GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
      char txt[384];
      snprintf(txt, sizeof(txt), "%s  (%.1f MB)", ent->d_name, mb);
      GtkWidget *lbl = gtk_label_new(txt);
      gtk_widget_set_halign(lbl, GTK_ALIGN_START);
      gtk_box_pack_start(GTK_BOX(row), lbl, TRUE, TRUE, 0);

      GtkWidget *del = gtk_button_new_with_label("Delete");
      gtk_style_context_add_class(gtk_widget_get_style_context(del), "act-btn");
      g_object_set_data_full(G_OBJECT(del), "model-path", g_strdup(full),
                             g_free);
      g_signal_connect(del, "clicked", G_CALLBACK(on_delete_model), st);
      gtk_box_pack_start(GTK_BOX(row), del, FALSE, FALSE, 0);

      gtk_box_pack_start(GTK_BOX(st->models_box), row, FALSE, FALSE, 0);
      found++;
    }
    closedir(d);
  }

  if (found == 0) {
    GtkWidget *empty = gtk_label_new(
        "No GGUF models installed in /usr/share/feather/models yet.");
    gtk_widget_set_halign(empty, GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(st->models_box), empty, FALSE, FALSE, 0);
  }
  gtk_widget_show_all(st->models_box);
}

static void on_download_done(GPid pid, gint status, gpointer data) {
  SettingsState *st = (SettingsState *)data;
  g_spawn_close_pid(pid);
  st->downloading = FALSE;
  if (g_spawn_check_wait_status(status, NULL)) {
    gtk_label_set_text(
        GTK_LABEL(st->model_status_lbl),
        "Model downloaded! Click 'Restart featherd' to activate.");
    run_bg("notify-send 'FeatherOS AI Models' 'Model download complete' "
           "2>/dev/null &");
  } else {
    gtk_label_set_text(
        GTK_LABEL(st->model_status_lbl),
        "Download failed. Check network connection in Network tab.");
  }
  refresh_installed_models(st);
}

static void on_download_model(GtkWidget *w, gpointer data) {
  SettingsState *st = (SettingsState *)data;
  if (st->downloading) {
    gtk_label_set_text(GTK_LABEL(st->model_status_lbl),
                       "A model download is already in progress...");
    return;
  }
  int idx = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "model-idx"));
  const ModelEntry *m = &kCatalogModels[idx];

  char cmd[1024];
  snprintf(cmd, sizeof(cmd),
           "mkdir -p /usr/share/feather/models && curl -fL -sS '%s' -o "
           "'/usr/share/feather/models/%s.part' && mv "
           "'/usr/share/feather/models/%s.part' '/usr/share/feather/models/%s'",
           m->url, m->filename, m->filename, m->filename);

  gchar *argv[] = {"/bin/sh", "-c", cmd, NULL};
  GPid pid = 0;
  if (g_spawn_async(NULL, argv, NULL, G_SPAWN_DO_NOT_REAP_CHILD, NULL, NULL,
                    &pid, NULL)) {
    st->downloading = TRUE;
    char msg[256];
    snprintf(msg, sizeof(msg), "Downloading %s...", m->filename);
    gtk_label_set_text(GTK_LABEL(st->model_status_lbl), msg);
    g_child_watch_add(pid, on_download_done, st);
  } else {
    gtk_label_set_text(GTK_LABEL(st->model_status_lbl),
                       "Failed to start download.");
  }
}

static void on_open_net_mgr(GtkWidget *w, gpointer data) {
  (void)w;
  (void)data;
  run_bg("/usr/bin/feather-net >/dev/null 2>&1 &");
}

static void on_restart_featherd(GtkWidget *w, gpointer data) {
  (void)w;
  SettingsState *st = (SettingsState *)data;
  run_bg("pkill featherd 2>/dev/null; sleep 0.2; /usr/bin/featherd "
         ">/var/log/featherd.log 2>&1 &");
  gtk_label_set_text(GTK_LABEL(st->model_status_lbl),
                     "featherd restarted with updated models.");
}

static void refresh_snapshots(SettingsState *st) {
  gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(st->snap_combo));
  FILE *fp = popen("/usr/bin/feather-snapshot list 2>/dev/null", "r");
  int count = 0;
  if (fp) {
    char line[256];
    while (fgets(line, sizeof(line), fp)) {
      size_t l = strlen(line);
      while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r'))
        line[--l] = '\0';
      if (!l || line[0] == '(')
        continue;
      gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(st->snap_combo), line, line);
      count++;
    }
    pclose(fp);
  }
  if (count > 0)
    gtk_combo_box_set_active(GTK_COMBO_BOX(st->snap_combo), 0);
  else {
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(st->snap_combo), "",
                              "(no snapshots yet)");
    gtk_combo_box_set_active(GTK_COMBO_BOX(st->snap_combo), 0);
  }
}

static void on_snap_create(GtkWidget *w, gpointer data) {
  (void)w;
  SettingsState *st = (SettingsState *)data;
  int rc = system("/usr/bin/feather-snapshot create >/dev/null 2>&1");
  refresh_snapshots(st);
  gtk_label_set_text(GTK_LABEL(st->snap_status_lbl),
                     rc == 0 ? "Snapshot created in /mnt/feather/snapshots."
                             : "Snapshot failed (check persistent storage).");
}

static void on_snap_restore(GtkWidget *w, gpointer data) {
  (void)w;
  SettingsState *st = (SettingsState *)data;
  const char *name = gtk_combo_box_get_active_id(GTK_COMBO_BOX(st->snap_combo));
  if (!name || !name[0]) {
    gtk_label_set_text(GTK_LABEL(st->snap_status_lbl),
                       "Select a snapshot to restore.");
    return;
  }
  char cmd[512];
  snprintf(cmd, sizeof(cmd),
           "/usr/bin/feather-snapshot restore '%s' >/dev/null 2>&1", name);
  int rc = system(cmd);
  gtk_label_set_text(GTK_LABEL(st->snap_status_lbl),
                     rc == 0 ? "Snapshot restored! Reboot to apply cleanly."
                             : "Restore failed.");
}

static void on_factory_reset(GtkWidget *w, gpointer data) {
  (void)w;
  SettingsState *st = (SettingsState *)data;
  int rc = system("/usr/bin/feather-snapshot factory-reset >/dev/null 2>&1");
  gtk_label_set_text(
      GTK_LABEL(st->snap_status_lbl),
      rc == 0 ? "OverlayFS reset to factory defaults. Reboot to apply."
              : "Factory reset failed.");
}

static char *read_cmd_output(const char *cmd);

static void on_bt_cmd(GtkWidget *w, gpointer data) {
  SettingsState *st = (SettingsState *)data;
  const char *bt_cmd = (const char *)g_object_get_data(G_OBJECT(w), "bt-cmd");
  if (bt_cmd)
    (void)system(bt_cmd);
  char *out =
      read_cmd_output("bluetoothctl show 2>/dev/null || echo 'No Bluetooth "
                      "adapter detected (bluez ready on hardware)'");
  gtk_label_set_text(GTK_LABEL(st->bt_lbl), out);
  g_free(out);
}

static void on_change_password(GtkWidget *w, gpointer data) {
  (void)w;
  SettingsState *st = (SettingsState *)data;
  const char *user = gtk_combo_box_get_active_id(GTK_COMBO_BOX(st->user_combo));
  const char *pass = gtk_entry_get_text(GTK_ENTRY(st->pass_entry));
  if (!user || !pass || !pass[0]) {
    gtk_label_set_text(GTK_LABEL(st->user_status),
                       "Please enter a non-empty password.");
    return;
  }
  char cmd[512];
  snprintf(cmd, sizeof(cmd), "printf '%%s:%%s\\n' '%s' '%s' | chpasswd", user,
           pass);
  if (system(cmd) == 0) {
    gtk_entry_set_text(GTK_ENTRY(st->pass_entry), "");
    gtk_label_set_text(GTK_LABEL(st->user_status),
                       "Password updated successfully.");
    run_bg("notify-send 'FeatherOS Users' 'Password updated' 2>/dev/null &");
  } else {
    gtk_label_set_text(GTK_LABEL(st->user_status),
                       "Failed to update password.");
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

static void on_brightness_changed(GtkRange *r, gpointer data) {
  (void)data;
  int v = (int)gtk_range_get_value(r);
  char cmd[128];
  snprintf(cmd, sizeof(cmd), "brightnessctl set %d%% >/dev/null 2>&1", v);
  run_bg(cmd);
}

static void on_nightlight_clicked(GtkWidget *w, gpointer data) {
  (void)w;
  (void)data;
  run_bg("sh -c 'pkill -x wlsunset || (wlsunset -t 4000 -T 6500 >/dev/null "
         "2>&1 &)'");
  run_bg("notify-send -t 1200 'FeatherOS Display' 'Toggled Night Light "
         "(wlsunset)' 2>/dev/null &");
}

static void on_idle_lock_clicked(GtkWidget *w, gpointer data) {
  (void)w;
  (void)data;
  run_bg("sh -c 'pkill -x swayidle || (swayidle -w timeout 300 \"swaylock -f\" "
         "before-sleep \"swaylock -f\" >/dev/null 2>&1 &)'");
  run_bg("notify-send -t 1200 'FeatherOS Security' 'Toggled 5-min Auto-Lock "
         "(swayidle)' 2>/dev/null &");
}

static void on_check_updates(GtkWidget *w, gpointer data) {
  (void)w;
  GtkWidget *lbl = (GtkWidget *)data;
  char *tag = read_cmd_output(
      "curl -fsSL --max-time 5 "
      "https://api.github.com/repos/nivas4506/FeatherOS/releases/latest "
      "2>/dev/null "
      "| sed -n 's/.*\"tag_name\":[[:space:]]*\"\\([^\"]*\\)\".*/\\1/p' | head "
      "-n 1");
  size_t l = strlen(tag);
  while (l > 0 && (tag[l - 1] == '\n' || tag[l - 1] == '\r'))
    tag[--l] = '\0';
  if (!tag[0] || strcmp(tag, "(unavailable)") == 0) {
    gtk_label_set_text(
        GTK_LABEL(lbl),
        "Could not reach GitHub Releases (check Network Manager).");
  } else if (strcmp(tag, "v1.0.0") == 0) {
    gtk_label_set_text(GTK_LABEL(lbl), "FeatherOS v1.0.0 is up to date.");
  } else {
    char msg[256];
    snprintf(msg, sizeof(msg), "Latest GitHub release: %s (current: v1.0.0)",
             tag);
    gtk_label_set_text(GTK_LABEL(lbl), msg);
  }
  g_free(tag);
}

static GtkWidget *make_section_label(const char *text) {
  GtkWidget *lbl = gtk_label_new(text);
  gtk_widget_set_halign(lbl, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(lbl), "sec-title");
  return lbl;
}

static void apply_css(void) {
  const char *css =
      "stacksidebar list { background-color: #0b101d; border-right: 1px solid "
      "rgba(148, 163, 184, 0.14); min-width: 160px; }"
      "stacksidebar row { padding: 10px 14px; color: #94a3b8; }"
      "stacksidebar row:selected { background-color: #1d4ed8; color: #ffffff; "
      "font-weight: bold; }";

  feather_apply_theme(css);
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
  gtk_box_pack_start(GTK_BOX(p_app),
                     make_section_label("Appearance & Wallpaper"), FALSE, FALSE,
                     0);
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
  GtkWidget *theme_info =
      gtk_label_new("Active Theme:  FeatherDark (labwc)  •  Papirus-Dark Icons "
                    " •  Adwaita Dark GTK3");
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

  const char *modes[] = {"1024x768", "1280x720", "1280x800",
                         "1440x900", "1600x900", "1920x1080"};
  for (int i = 0; i < 6; i++) {
    GtkWidget *b = gtk_button_new_with_label(modes[i]);
    gtk_style_context_add_class(gtk_widget_get_style_context(b), "act-btn");
    g_signal_connect(b, "clicked", G_CALLBACK(on_resolution_clicked),
                     (gpointer)modes[i]);
    gtk_grid_attach(GTK_GRID(d_grid), b, i % 3, i / 3, 1, 1);
  }

  gtk_box_pack_start(GTK_BOX(p_disp),
                     make_section_label("Brightness, Night Light & Idle Lock"),
                     FALSE, FALSE, 4);
  GtkWidget *br_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
  GtkWidget *br_lbl = gtk_label_new("Brightness:");
  GtkWidget *br_scale =
      gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 10, 100, 5);
  gtk_range_set_value(GTK_RANGE(br_scale), 80);
  g_signal_connect(br_scale, "value-changed", G_CALLBACK(on_brightness_changed),
                   NULL);
  gtk_box_pack_start(GTK_BOX(br_row), br_lbl, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(br_row), br_scale, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(p_disp), br_row, FALSE, FALSE, 2);

  GtkWidget *disp_toggles = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
  GtkWidget *nl_btn = gtk_button_new_with_label("Toggle Night Light (4000K)");
  gtk_style_context_add_class(gtk_widget_get_style_context(nl_btn), "act-btn");
  g_signal_connect(nl_btn, "clicked", G_CALLBACK(on_nightlight_clicked), NULL);
  GtkWidget *idle_btn = gtk_button_new_with_label("Toggle Auto-Lock (5m Idle)");
  gtk_style_context_add_class(gtk_widget_get_style_context(idle_btn),
                              "act-btn");
  g_signal_connect(idle_btn, "clicked", G_CALLBACK(on_idle_lock_clicked), NULL);
  gtk_box_pack_start(GTK_BOX(disp_toggles), nl_btn, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(disp_toggles), idle_btn, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(p_disp), disp_toggles, FALSE, FALSE, 2);

  gtk_stack_add_titled(GTK_STACK(stack), p_disp, "display", "Display");

  /* --- Tab 3: AI & System --- */
  GtkWidget *p_ai = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width(GTK_CONTAINER(p_ai), 20);
  gtk_box_pack_start(GTK_BOX(p_ai),
                     make_section_label("FeatherOS AI Core & Storage"), FALSE,
                     FALSE, 0);
  char *ai_status = read_cmd_output("/usr/bin/feather-ai status 2>&1");
  GtkWidget *ai_lbl = gtk_label_new(ai_status);
  gtk_widget_set_halign(ai_lbl, GTK_ALIGN_START);
  gtk_label_set_selectable(GTK_LABEL(ai_lbl), TRUE);
  gtk_style_context_add_class(gtk_widget_get_style_context(ai_lbl), "card");
  gtk_style_context_add_class(gtk_widget_get_style_context(ai_lbl), "mono");
  gtk_box_pack_start(GTK_BOX(p_ai), ai_lbl, FALSE, FALSE, 4);
  g_free(ai_status);

  GtkWidget *inst_btn =
      gtk_button_new_with_label("Launch FeatherOS Graphical Installer");
  gtk_style_context_add_class(gtk_widget_get_style_context(inst_btn),
                              "act-btn");
  g_signal_connect(inst_btn, "clicked", G_CALLBACK(on_open_installer), NULL);
  gtk_box_pack_start(GTK_BOX(p_ai), inst_btn, FALSE, FALSE, 4);
  gtk_stack_add_titled(GTK_STACK(stack), p_ai, "ai", "AI & Storage");

  /* --- Tab 4: AI Models (SLM & VLM) --- */
  SettingsState *st = g_new0(SettingsState, 1);
  GtkWidget *p_models_scroll = gtk_scrolled_window_new(NULL, NULL);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(p_models_scroll),
                                 GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  GtkWidget *p_models = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
  gtk_container_set_border_width(GTK_CONTAINER(p_models), 20);
  gtk_container_add(GTK_CONTAINER(p_models_scroll), p_models);

  gtk_box_pack_start(GTK_BOX(p_models),
                     make_section_label("AI Model Manager (SLM & VLM)"), FALSE,
                     FALSE, 0);

  st->models_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
  gtk_style_context_add_class(gtk_widget_get_style_context(st->models_box),
                              "card");
  gtk_box_pack_start(GTK_BOX(p_models), st->models_box, FALSE, FALSE, 2);
  refresh_installed_models(st);

  GtkWidget *m_ctrl = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_box_pack_start(GTK_BOX(p_models), m_ctrl, FALSE, FALSE, 2);

  GtkWidget *rst_btn = gtk_button_new_with_label("Restart featherd");
  gtk_style_context_add_class(gtk_widget_get_style_context(rst_btn), "act-btn");
  g_signal_connect(rst_btn, "clicked", G_CALLBACK(on_restart_featherd), st);
  gtk_box_pack_start(GTK_BOX(m_ctrl), rst_btn, FALSE, FALSE, 0);

  GtkWidget *net_btn = gtk_button_new_with_label("Network Manager");
  gtk_style_context_add_class(gtk_widget_get_style_context(net_btn), "act-btn");
  g_signal_connect(net_btn, "clicked", G_CALLBACK(on_open_net_mgr), NULL);
  gtk_box_pack_start(GTK_BOX(m_ctrl), net_btn, FALSE, FALSE, 0);

  st->model_status_lbl =
      gtk_label_new("Models stored in /usr/share/feather/models");
  gtk_widget_set_halign(st->model_status_lbl, GTK_ALIGN_START);
  gtk_box_pack_start(GTK_BOX(m_ctrl), st->model_status_lbl, TRUE, TRUE, 4);

  GtkWidget *cat_lbl =
      gtk_label_new("Curated Hugging Face Models (1-Click Download):");
  gtk_widget_set_halign(cat_lbl, GTK_ALIGN_START);
  gtk_box_pack_start(GTK_BOX(p_models), cat_lbl, FALSE, FALSE, 4);

  for (int i = 0; i < (int)(sizeof(kCatalogModels) / sizeof(kCatalogModels[0]));
       i++) {
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(row), "card");

    GtkWidget *info = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget *t = gtk_label_new(kCatalogModels[i].name);
    gtk_widget_set_halign(t, GTK_ALIGN_START);
    GtkWidget *d = gtk_label_new(kCatalogModels[i].desc);
    gtk_widget_set_halign(d, GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(info), t, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(info), d, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), info, TRUE, TRUE, 0);

    GtkWidget *dl = gtk_button_new_with_label("Download");
    gtk_style_context_add_class(gtk_widget_get_style_context(dl), "act-btn");
    g_object_set_data(G_OBJECT(dl), "model-idx", GINT_TO_POINTER(i));
    g_signal_connect(dl, "clicked", G_CALLBACK(on_download_model), st);
    gtk_box_pack_start(GTK_BOX(row), dl, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(p_models), row, FALSE, FALSE, 0);
  }
  gtk_stack_add_titled(GTK_STACK(stack), p_models_scroll, "models",
                       "AI Models");

  /* --- Tab 5: Snapshots & Reset --- */
  GtkWidget *p_snap = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width(GTK_CONTAINER(p_snap), 20);
  gtk_box_pack_start(GTK_BOX(p_snap),
                     make_section_label("System Snapshots & Factory Reset"),
                     FALSE, FALSE, 0);

  st->snap_combo = gtk_combo_box_text_new();
  gtk_box_pack_start(GTK_BOX(p_snap), st->snap_combo, FALSE, FALSE, 0);
  refresh_snapshots(st);

  GtkWidget *s_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_box_pack_start(GTK_BOX(p_snap), s_row, FALSE, FALSE, 0);

  GtkWidget *b_sc = gtk_button_new_with_label("Create Snapshot");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_sc),
                              "primary-btn");
  g_signal_connect(b_sc, "clicked", G_CALLBACK(on_snap_create), st);
  gtk_box_pack_start(GTK_BOX(s_row), b_sc, FALSE, FALSE, 0);

  GtkWidget *b_sr = gtk_button_new_with_label("Restore Selected");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_sr), "act-btn");
  g_signal_connect(b_sr, "clicked", G_CALLBACK(on_snap_restore), st);
  gtk_box_pack_start(GTK_BOX(s_row), b_sr, FALSE, FALSE, 0);

  GtkWidget *b_fr = gtk_button_new_with_label("Factory Reset");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_fr), "danger-btn");
  g_signal_connect(b_fr, "clicked", G_CALLBACK(on_factory_reset), st);
  gtk_box_pack_start(GTK_BOX(s_row), b_fr, FALSE, FALSE, 0);

  st->snap_status_lbl = gtk_label_new(
      "Snapshots back up /mnt/feather/overlay/upper (apps, settings & files).");
  gtk_widget_set_halign(st->snap_status_lbl, GTK_ALIGN_START);
  gtk_box_pack_start(GTK_BOX(p_snap), st->snap_status_lbl, FALSE, FALSE, 2);
  gtk_stack_add_titled(GTK_STACK(stack), p_snap, "snapshots", "Snapshots");

  /* --- Tab 6: Bluetooth --- */
  GtkWidget *p_bt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width(GTK_CONTAINER(p_bt), 20);
  gtk_box_pack_start(GTK_BOX(p_bt), make_section_label("Bluetooth (BlueZ)"),
                     FALSE, FALSE, 0);

  char *bt_init =
      read_cmd_output("bluetoothctl show 2>/dev/null || echo 'No Bluetooth "
                      "adapter detected (bluez ready on hardware)'");
  st->bt_lbl = gtk_label_new(bt_init);
  gtk_widget_set_halign(st->bt_lbl, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(st->bt_lbl), "card");
  gtk_style_context_add_class(gtk_widget_get_style_context(st->bt_lbl), "mono");
  gtk_box_pack_start(GTK_BOX(p_bt), st->bt_lbl, FALSE, FALSE, 2);
  g_free(bt_init);

  GtkWidget *bt_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_box_pack_start(GTK_BOX(p_bt), bt_row, FALSE, FALSE, 0);

  GtkWidget *b_bon = gtk_button_new_with_label("Power On");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_bon), "act-btn");
  g_object_set_data(G_OBJECT(b_bon), "bt-cmd",
                    "bluetoothctl power on >/dev/null 2>&1");
  g_signal_connect(b_bon, "clicked", G_CALLBACK(on_bt_cmd), st);
  gtk_box_pack_start(GTK_BOX(bt_row), b_bon, FALSE, FALSE, 0);

  GtkWidget *b_boff = gtk_button_new_with_label("Power Off");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_boff), "act-btn");
  g_object_set_data(G_OBJECT(b_boff), "bt-cmd",
                    "bluetoothctl power off >/dev/null 2>&1");
  g_signal_connect(b_boff, "clicked", G_CALLBACK(on_bt_cmd), st);
  gtk_box_pack_start(GTK_BOX(bt_row), b_boff, FALSE, FALSE, 0);

  GtkWidget *b_bscan = gtk_button_new_with_label("Open bluetoothctl");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_bscan), "act-btn");
  g_object_set_data(G_OBJECT(b_bscan), "bt-cmd",
                    "foot -T 'Bluetooth' bluetoothctl >/dev/null 2>&1 &");
  g_signal_connect(b_bscan, "clicked", G_CALLBACK(on_bt_cmd), st);
  gtk_box_pack_start(GTK_BOX(bt_row), b_bscan, FALSE, FALSE, 0);

  gtk_stack_add_titled(GTK_STACK(stack), p_bt, "bluetooth", "Bluetooth");

  /* --- Tab 7: Users & Password --- */
  GtkWidget *p_users = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
  gtk_container_set_border_width(GTK_CONTAINER(p_users), 20);
  gtk_box_pack_start(GTK_BOX(p_users), make_section_label("Users & Password"),
                     FALSE, FALSE, 0);

  st->user_combo = gtk_combo_box_text_new();
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(st->user_combo), "feather",
                            "feather (Standard User)");
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(st->user_combo), "root",
                            "root (Administrator)");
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
  gtk_style_context_add_class(gtk_widget_get_style_context(st->net_lbl),
                              "card");
  gtk_style_context_add_class(gtk_widget_get_style_context(st->net_lbl),
                              "mono");
  gtk_box_pack_start(GTK_BOX(p_net), st->net_lbl, FALSE, FALSE, 4);
  g_free(net_info);

  GtkWidget *dhcp_btn = gtk_button_new_with_label("Renew DHCP Lease (eth0)");
  gtk_style_context_add_class(gtk_widget_get_style_context(dhcp_btn),
                              "act-btn");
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
           "OS:          FeatherOS v1.0.0 (AI-Native Wayland Linux)\n"
           "Kernel:      %s %s (%s)\n"
           "Compositor:  labwc (wlroots Wayland) + waybar + feather-apps\n"
           "AI Engine:   featherd + llama.cpp (SmolLM2-135M + SmolVLM-256M)\n"
           "Base:        Alpine Linux 3.21 (musl libc) + LZ4 zRAM\n",
           u.sysname, u.release, u.machine);
  GtkWidget *about_lbl = gtk_label_new(about_buf);
  gtk_widget_set_halign(about_lbl, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(about_lbl), "card");
  gtk_style_context_add_class(gtk_widget_get_style_context(about_lbl), "mono");
  gtk_box_pack_start(GTK_BOX(p_about), about_lbl, FALSE, FALSE, 4);

  GtkWidget *upd_status = gtk_label_new("Installed release: v1.0.0");
  gtk_widget_set_halign(upd_status, GTK_ALIGN_START);
  GtkWidget *upd_btn = gtk_button_new_with_label("Check for Updates (GitHub)");
  gtk_style_context_add_class(gtk_widget_get_style_context(upd_btn), "act-btn");
  g_signal_connect(upd_btn, "clicked", G_CALLBACK(on_check_updates),
                   upd_status);
  gtk_box_pack_start(GTK_BOX(p_about), upd_btn, FALSE, FALSE, 2);
  gtk_box_pack_start(GTK_BOX(p_about), upd_status, FALSE, FALSE, 2);
  gtk_stack_add_titled(GTK_STACK(stack), p_about, "about", "About");

  /* --- Tab 10: Shortcuts --- */
  GtkWidget *p_keys = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
  gtk_container_set_border_width(GTK_CONTAINER(p_keys), 20);
  gtk_box_pack_start(GTK_BOX(p_keys),
                     make_section_label("Super Key Shortcuts (labwc)"), FALSE,
                     FALSE, 0);
  GtkWidget *keys_lbl = gtk_label_new(
      "Super + Space          AI Overlay (feather-hud)\n"
      "Super + A              Full Feather AI Assistant\n"
      "Super + D / Super + K  Command Palette & App Launcher\n"
      "Super + C              Quick Control Center & Notifications\n"
      "Super + Return         Terminal (foot)\n"
      "Super + E              File Manager (thunar)\n"
      "Super + L              Lock Screen (swaylock)\n"
      "Super + 1..4           Switch Virtual Workspaces 1-4\n"
      "Super + Shift + L/R    Previous / Next Workspace\n"
      "Super + Left/Right     Snap Window Left / Right\n"
      "Super + Up / Super + F Maximize / Fullscreen Window\n"
      "Super + ?              Open This Shortcuts Reference");
  gtk_widget_set_halign(keys_lbl, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(keys_lbl), "card");
  gtk_style_context_add_class(gtk_widget_get_style_context(keys_lbl), "mono");
  gtk_box_pack_start(GTK_BOX(p_keys), keys_lbl, FALSE, FALSE, 4);
  gtk_stack_add_titled(GTK_STACK(stack), p_keys, "shortcuts", "Shortcuts");

  gtk_widget_show_all(win);
  if (argc >= 2 && strcmp(argv[1], "--shortcuts") == 0) {
    gtk_stack_set_visible_child_name(GTK_STACK(stack), "shortcuts");
  }
  gtk_main();
  return 0;
}
