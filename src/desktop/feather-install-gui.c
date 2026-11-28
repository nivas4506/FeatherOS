/*
 * feather-install-gui - FeatherOS Graphical Disk Installer (GTK3/Wayland)
 *
 * Wraps /usr/bin/feather-install in a native Linux distribution installer UI:
 *   - Enumerates target block devices via lsblk
 *   - Verifies bootable SquashFS / ISO source availability
 *   - Requires explicit erase confirmation before partitioning
 *   - Streams live installation progress & logs asynchronously
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct {
  GtkWidget *win;
  GtkWidget *disk_combo;
  GtkWidget *src_label;
  GtkWidget *confirm_chk;
  GtkWidget *install_btn;
  GtkWidget *refresh_btn;
  GtkWidget *progress;
  GtkWidget *status_lbl;
  GtkTextBuffer *log_buf;
  GtkWidget *log_view;
  gboolean running;
  guint pulse_id;
} InstallerState;

static void apply_css(void) {
  const char *css =
      "window { background-color: #0e1320; color: #e6edf7; font-family: 'DejaVu Sans', sans-serif; }"
      ".title-lbl { font-size: 20px; font-weight: bold; color: #ffffff; }"
      ".sub-lbl { font-size: 12px; color: #8da2c9; }"
      ".card { background-color: #151c30; border: 1px solid #263456; border-radius: 10px; padding: 14px; }"
      ".warn-box { background-color: #291820; border: 1px solid #6b293e; border-radius: 8px; padding: 10px 12px; color: #ffadc2; }"
      ".ok-badge { color: #7ee787; font-weight: bold; }"
      ".err-badge { color: #ff7b72; font-weight: bold; }"
      ".primary-btn { background-image: none; background-color: #2563eb; color: #ffffff; border: 1px solid #3b82f6; border-radius: 8px; padding: 9px 18px; font-weight: bold; }"
      ".primary-btn:hover { background-color: #1d4ed8; }"
      ".primary-btn:disabled { background-color: #1c253d; color: #5d6f94; border-color: #263352; }"
      ".sec-btn { background-image: none; background-color: #1b243c; color: #dce7fa; border: 1px solid #2e3e66; border-radius: 8px; padding: 7px 14px; }"
      ".sec-btn:hover { background-color: #273456; }"
      "textview, textview text { background-color: #090d16; color: #c7d5f0; font-family: 'JetBrains Mono', 'DejaVu Sans Mono', monospace; font-size: 11px; }";

  GtkCssProvider *p = gtk_css_provider_new();
  gtk_css_provider_load_from_data(p, css, -1, NULL);
  gtk_style_context_add_provider_for_screen(
      gdk_screen_get_default(), GTK_STYLE_PROVIDER(p),
      GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  g_object_unref(p);
}

static void append_log(InstallerState *st, const char *text) {
  GtkTextIter end;
  gtk_text_buffer_get_end_iter(st->log_buf, &end);
  gtk_text_buffer_insert(st->log_buf, &end, text, -1);
  gtk_text_buffer_get_end_iter(st->log_buf, &end);
  GtkTextMark *mark = gtk_text_buffer_get_insert(st->log_buf);
  gtk_text_buffer_move_mark(st->log_buf, mark, &end);
  gtk_text_view_scroll_mark_onscreen(GTK_TEXT_VIEW(st->log_view), mark);
}

static void update_install_sensitivity(InstallerState *st) {
  const char *disk = gtk_combo_box_get_active_id(GTK_COMBO_BOX(st->disk_combo));
  gboolean confirmed =
      gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(st->confirm_chk));
  gboolean can_run = (!st->running && disk && disk[0] == '/' && confirmed);
  gtk_widget_set_sensitive(st->install_btn, can_run);
  gtk_widget_set_sensitive(st->disk_combo, !st->running);
  gtk_widget_set_sensitive(st->refresh_btn, !st->running);
  gtk_widget_set_sensitive(st->confirm_chk, !st->running);
}

static void populate_disks(InstallerState *st) {
  gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(st->disk_combo));

  FILE *fp = popen(
      "lsblk -d -n -p -o NAME,SIZE,MODEL,TRAN 2>/dev/null | grep -v '/dev/loop' | grep -v '/dev/sr'",
      "r");
  int count = 0;
  if (fp) {
    char line[256];
    while (fgets(line, sizeof(line), fp)) {
      size_t len = strlen(line);
      while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
        line[--len] = '\0';
      if (len == 0)
        continue;
      char dev[64] = {0};
      if (sscanf(line, "%63s", dev) == 1 && dev[0] == '/') {
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(st->disk_combo), dev,
                                  line);
        count++;
      }
    }
    pclose(fp);
  }

  if (count > 0) {
    gtk_combo_box_set_active(GTK_COMBO_BOX(st->disk_combo), 0);
  } else {
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(st->disk_combo), "",
                              "No target hard disks detected");
    gtk_combo_box_set_active(GTK_COMBO_BOX(st->disk_combo), 0);
  }
  update_install_sensitivity(st);
}

static void check_boot_source(InstallerState *st) {
  gboolean has_iso = (access("/dev/sr0", F_OK) == 0);
  gboolean has_boot = (access("/boot/bzImage", F_OK) == 0 &&
                       (access("/boot/featheros-root.squashfs", F_OK) == 0 ||
                        access("/boot/desktop_initramfs.cpio.gz", F_OK) == 0));
  if (has_iso) {
    gtk_label_set_text(GTK_LABEL(st->src_label),
                       "Install Media: Live ISO (/dev/sr0) ready");
    gtk_style_context_add_class(gtk_widget_get_style_context(st->src_label),
                                "ok-badge");
  } else if (has_boot) {
    gtk_label_set_text(GTK_LABEL(st->src_label),
                       "Install Media: Local /boot images ready");
    gtk_style_context_add_class(gtk_widget_get_style_context(st->src_label),
                                "ok-badge");
  } else {
    gtk_label_set_text(
        GTK_LABEL(st->src_label),
        "Install Media: Not found (boot from featheros.iso to install)");
    gtk_style_context_add_class(gtk_widget_get_style_context(st->src_label),
                                "err-badge");
  }
}

static gboolean on_pulse_timer(gpointer data) {
  InstallerState *st = (InstallerState *)data;
  if (!st->running)
    return G_SOURCE_REMOVE;
  gtk_progress_bar_pulse(GTK_PROGRESS_BAR(st->progress));
  return G_SOURCE_CONTINUE;
}

static gboolean on_pipe_io(GIOChannel *chan, GIOCondition cond, gpointer data) {
  InstallerState *st = (InstallerState *)data;
  if (cond & G_IO_IN) {
    gchar *line = NULL;
    gsize len = 0;
    while (g_io_channel_read_line(chan, &line, &len, NULL, NULL) ==
           G_IO_STATUS_NORMAL) {
      if (line) {
        append_log(st, line);
        g_free(line);
        line = NULL;
      }
    }
  }
  if (cond & (G_IO_HUP | G_IO_ERR)) {
    return G_SOURCE_REMOVE;
  }
  return G_SOURCE_CONTINUE;
}

static void on_child_exit(GPid pid, gint status, gpointer data) {
  InstallerState *st = (InstallerState *)data;
  g_spawn_close_pid(pid);
  st->running = FALSE;
  if (st->pulse_id > 0) {
    g_source_remove(st->pulse_id);
    st->pulse_id = 0;
  }

  if (g_spawn_check_wait_status(status, NULL)) {
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(st->progress), 1.0);
    gtk_label_set_text(
        GTK_LABEL(st->status_lbl),
        "Installation complete! You can now reboot from your hard drive.");
    gtk_style_context_add_class(gtk_widget_get_style_context(st->status_lbl),
                                "ok-badge");
    (void)system("notify-send 'FeatherOS Installer' 'Installation complete! Safe to reboot.' 2>/dev/null &");
  } else {
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(st->progress), 0.0);
    gtk_label_set_text(GTK_LABEL(st->status_lbl),
                       "Installation failed. Review the log output below.");
    gtk_style_context_add_class(gtk_widget_get_style_context(st->status_lbl),
                                "err-badge");
  }
  update_install_sensitivity(st);
}

static void on_install_clicked(GtkWidget *w, gpointer data) {
  (void)w;
  InstallerState *st = (InstallerState *)data;
  const char *disk = gtk_combo_box_get_active_id(GTK_COMBO_BOX(st->disk_combo));
  if (!disk || disk[0] != '/')
    return;

  gtk_text_buffer_set_text(st->log_buf, "", 0);
  gtk_label_set_text(GTK_LABEL(st->status_lbl),
                     "Installing FeatherOS v0.4 to target disk...");
  gtk_style_context_remove_class(gtk_widget_get_style_context(st->status_lbl),
                                 "ok-badge");
  gtk_style_context_remove_class(gtk_widget_get_style_context(st->status_lbl),
                                 "err-badge");

  char cmd_line[512];
  snprintf(cmd_line, sizeof(cmd_line),
           "printf 'YES\\n' | /usr/bin/feather-install '%s' 2>&1", disk);

  gchar *argv[] = {"/bin/sh", "-c", cmd_line, NULL};
  GPid pid = 0;
  gint out_fd = -1;
  GError *err = NULL;

  if (!g_spawn_async_with_pipes(NULL, argv, NULL, G_SPAWN_DO_NOT_REAP_CHILD,
                                NULL, NULL, &pid, NULL, &out_fd, NULL, &err)) {
    append_log(st, err ? err->message : "Failed to start installer.\n");
    if (err)
      g_error_free(err);
    return;
  }

  st->running = TRUE;
  update_install_sensitivity(st);
  st->pulse_id = g_timeout_add(120, on_pulse_timer, st);

  GIOChannel *chan = g_io_channel_unix_new(out_fd);
  g_io_channel_set_encoding(chan, NULL, NULL);
  g_io_channel_set_flags(chan, G_IO_FLAG_NONBLOCK, NULL);
  g_io_channel_set_close_on_unref(chan, TRUE);
  g_io_add_watch(chan, G_IO_IN | G_IO_HUP | G_IO_ERR, on_pipe_io, st);
  g_io_channel_unref(chan);

  g_child_watch_add(pid, on_child_exit, st);
}

static void on_refresh_clicked(GtkWidget *w, gpointer data) {
  (void)w;
  InstallerState *st = (InstallerState *)data;
  populate_disks(st);
  check_boot_source(st);
}

static void on_confirm_toggled(GtkToggleButton *b, gpointer data) {
  (void)b;
  update_install_sensitivity((InstallerState *)data);
}

static void on_disk_changed(GtkComboBox *c, gpointer data) {
  (void)c;
  update_install_sensitivity((InstallerState *)data);
}

int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  apply_css();

  InstallerState *st = g_new0(InstallerState, 1);

  st->win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(st->win), "Install FeatherOS 0.4");
  gtk_window_set_default_size(GTK_WINDOW(st->win), 680, 500);
  gtk_window_set_position(GTK_WINDOW(st->win), GTK_WIN_POS_CENTER);
  g_signal_connect(st->win, "destroy", G_CALLBACK(gtk_main_quit), NULL);

  GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width(GTK_CONTAINER(root), 18);
  gtk_container_add(GTK_CONTAINER(st->win), root);

  /* Header */
  GtkWidget *hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
  gtk_box_pack_start(GTK_BOX(root), hdr, FALSE, FALSE, 0);

  GtkWidget *icon =
      gtk_image_new_from_icon_name("drive-harddisk", GTK_ICON_SIZE_DIALOG);
  gtk_box_pack_start(GTK_BOX(hdr), icon, FALSE, FALSE, 0);

  GtkWidget *hdr_text = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
  gtk_box_pack_start(GTK_BOX(hdr), hdr_text, TRUE, TRUE, 0);

  GtkWidget *title = gtk_label_new("Install FeatherOS v0.4 to Disk");
  gtk_widget_set_halign(title, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(title), "title-lbl");
  gtk_box_pack_start(GTK_BOX(hdr_text), title, FALSE, FALSE, 0);

  GtkWidget *sub = gtk_label_new(
      "Partitions as ext4 (FEATHEROS), copies SquashFS + AI models, and installs GRUB.");
  gtk_widget_set_halign(sub, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(sub), "sub-lbl");
  gtk_box_pack_start(GTK_BOX(hdr_text), sub, FALSE, FALSE, 0);

  /* Target card */
  GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
  gtk_style_context_add_class(gtk_widget_get_style_context(card), "card");
  gtk_box_pack_start(GTK_BOX(root), card, FALSE, FALSE, 0);

  st->src_label = gtk_label_new("");
  gtk_widget_set_halign(st->src_label, GTK_ALIGN_START);
  gtk_box_pack_start(GTK_BOX(card), st->src_label, FALSE, FALSE, 0);

  GtkWidget *disk_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_box_pack_start(GTK_BOX(card), disk_row, FALSE, FALSE, 0);

  GtkWidget *disk_lbl = gtk_label_new("Target Disk:");
  gtk_box_pack_start(GTK_BOX(disk_row), disk_lbl, FALSE, FALSE, 0);

  st->disk_combo = gtk_combo_box_text_new();
  g_signal_connect(st->disk_combo, "changed", G_CALLBACK(on_disk_changed), st);
  gtk_box_pack_start(GTK_BOX(disk_row), st->disk_combo, TRUE, TRUE, 0);

  st->refresh_btn = gtk_button_new_with_label("Refresh");
  gtk_style_context_add_class(gtk_widget_get_style_context(st->refresh_btn),
                              "sec-btn");
  g_signal_connect(st->refresh_btn, "clicked", G_CALLBACK(on_refresh_clicked),
                   st);
  gtk_box_pack_start(GTK_BOX(disk_row), st->refresh_btn, FALSE, FALSE, 0);

  GtkWidget *warn = gtk_label_new(
      "Warning: All existing partitions and data on the selected disk will be erased.");
  gtk_widget_set_halign(warn, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(warn), "warn-box");
  gtk_box_pack_start(GTK_BOX(card), warn, FALSE, FALSE, 0);

  st->confirm_chk = gtk_check_button_new_with_label(
      "I understand this will erase the selected target disk and install FeatherOS.");
  g_signal_connect(st->confirm_chk, "toggled", G_CALLBACK(on_confirm_toggled),
                   st);
  gtk_box_pack_start(GTK_BOX(card), st->confirm_chk, FALSE, FALSE, 0);

  /* Progress & Status */
  st->progress = gtk_progress_bar_new();
  gtk_box_pack_start(GTK_BOX(root), st->progress, FALSE, FALSE, 0);

  st->status_lbl = gtk_label_new("Select a target disk and confirm to begin.");
  gtk_widget_set_halign(st->status_lbl, GTK_ALIGN_START);
  gtk_box_pack_start(GTK_BOX(root), st->status_lbl, FALSE, FALSE, 0);

  /* Live log */
  GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                 GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
  gtk_box_pack_start(GTK_BOX(root), scroll, TRUE, TRUE, 0);

  st->log_view = gtk_text_view_new();
  gtk_text_view_set_editable(GTK_TEXT_VIEW(st->log_view), FALSE);
  gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(st->log_view), GTK_WRAP_WORD_CHAR);
  st->log_buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(st->log_view));
  gtk_container_add(GTK_CONTAINER(scroll), st->log_view);

  /* Footer */
  GtkWidget *foot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
  gtk_box_pack_start(GTK_BOX(root), foot, FALSE, FALSE, 0);

  GtkWidget *close_btn = gtk_button_new_with_label("Close");
  gtk_style_context_add_class(gtk_widget_get_style_context(close_btn),
                              "sec-btn");
  g_signal_connect(close_btn, "clicked", G_CALLBACK(gtk_main_quit), NULL);
  gtk_box_pack_start(GTK_BOX(foot), close_btn, FALSE, FALSE, 0);

  GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
  gtk_box_pack_start(GTK_BOX(foot), spacer, TRUE, TRUE, 0);

  st->install_btn = gtk_button_new_with_label("Install FeatherOS");
  gtk_style_context_add_class(gtk_widget_get_style_context(st->install_btn),
                              "primary-btn");
  g_signal_connect(st->install_btn, "clicked", G_CALLBACK(on_install_clicked),
                   st);
  gtk_box_pack_start(GTK_BOX(foot), st->install_btn, FALSE, FALSE, 0);

  populate_disks(st);
  check_boot_source(st);

  gtk_widget_show_all(st->win);
  gtk_main();
  return 0;
}
