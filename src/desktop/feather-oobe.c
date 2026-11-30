/*
 * feather-oobe.c - FeatherOS v0.9 First-Boot Setup Wizard (OOBE)
 * Lets the user create a custom account (or keep 'feather'), set hostname,
 * timezone, and keyboard layout on first desktop boot.
 */
#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "feather-ui.h"

typedef struct {
  GtkWidget *win;
  GtkWidget *user_entry;
  GtkWidget *pass_entry;
  GtkWidget *host_entry;
  GtkWidget *tz_combo;
  GtkWidget *kb_combo;
  GtkWidget *status_lbl;
} OobeApp;

static void mark_done_and_quit(void) {
  (void)system("doas sh -c 'touch /etc/feather-oobe-done' >/dev/null 2>&1 || touch /tmp/feather-oobe-done");
  gtk_main_quit();
}

static void on_skip(GtkWidget *w, gpointer data) {
  (void)w;
  (void)data;
  mark_done_and_quit();
}

static void on_finish(GtkWidget *w, gpointer data) {
  (void)w;
  OobeApp *app = (OobeApp *)data;
  const char *user = gtk_entry_get_text(GTK_ENTRY(app->user_entry));
  const char *pass = gtk_entry_get_text(GTK_ENTRY(app->pass_entry));
  const char *host = gtk_entry_get_text(GTK_ENTRY(app->host_entry));
  const char *tz = gtk_combo_box_get_active_id(GTK_COMBO_BOX(app->tz_combo));
  const char *kb = gtk_combo_box_get_active_id(GTK_COMBO_BOX(app->kb_combo));

  if (!user || !user[0]) {
    gtk_label_set_text(GTK_LABEL(app->status_lbl), "Please enter a username.");
    return;
  }

  gchar *quser = g_shell_quote(user);
  gchar *qhost = g_shell_quote((host && host[0]) ? host : "featheros");
  gchar *qtz = g_shell_quote(tz ? tz : "UTC");
  gchar *qkb = g_shell_quote(kb ? kb : "us");

  char cmd[2048];
  if (pass && pass[0]) {
    gchar *qpass = g_shell_quote(pass);
    snprintf(cmd, sizeof(cmd),
             "doas sh -c 'id %s >/dev/null 2>&1 || adduser -D -s /bin/sh %s; "
             "for g in wheel seat video audio input; do addgroup %s $g 2>/dev/null || true; done; "
             "printf \"%%s:%%s\\n\" %s %s | chpasswd; "
             "echo %s > /etc/hostname; hostname %s 2>/dev/null || true; "
             "printf \"XKB_DEFAULT_LAYOUT=%%s\\n\" %s > /etc/feather-keymap; "
             "printf \"TZ=%%s\\n\" %s > /etc/feather-tz; "
             "touch /etc/feather-oobe-done' >/dev/null 2>&1",
             quser, quser, quser, quser, qpass, qhost, qhost, qkb, qtz);
    g_free(qpass);
  } else {
    snprintf(cmd, sizeof(cmd),
             "doas sh -c 'id %s >/dev/null 2>&1 || adduser -D -s /bin/sh %s; "
             "for g in wheel seat video audio input; do addgroup %s $g 2>/dev/null || true; done; "
             "echo %s > /etc/hostname; hostname %s 2>/dev/null || true; "
             "printf \"XKB_DEFAULT_LAYOUT=%%s\\n\" %s > /etc/feather-keymap; "
             "printf \"TZ=%%s\\n\" %s > /etc/feather-tz; "
             "touch /etc/feather-oobe-done' >/dev/null 2>&1",
             quser, quser, quser, qhost, qhost, qkb, qtz);
  }

  g_free(quser);
  g_free(qhost);
  g_free(qtz);
  g_free(qkb);

  int rc = system(cmd);
  if (rc == 0) {
    (void)system("notify-send -t 2000 'FeatherOS Setup' 'First-boot configuration saved!' 2>/dev/null &");
    gtk_main_quit();
  } else {
    gtk_label_set_text(GTK_LABEL(app->status_lbl),
                       "Setup applied partially (use Skip if running live without doas).");
  }
}

int main(int argc, char **argv) {
  if (access("/etc/feather-oobe-done", F_OK) == 0 ||
      access("/tmp/feather-oobe-done", F_OK) == 0) {
    return 0;
  }

  gtk_init(&argc, &argv);
  feather_apply_theme(NULL);

  OobeApp app;
  memset(&app, 0, sizeof(app));

  app.win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(app.win), "FeatherOS 0.9 First-Boot Setup");
  gtk_window_set_default_size(GTK_WINDOW(app.win), 520, 440);
  gtk_window_set_position(GTK_WINDOW(app.win), GTK_WIN_POS_CENTER);
  g_signal_connect(app.win, "destroy", G_CALLBACK(gtk_main_quit), NULL);

  GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width(GTK_CONTAINER(root), 20);
  gtk_container_add(GTK_CONTAINER(app.win), root);

  gtk_box_pack_start(
      GTK_BOX(root),
      feather_ui_header("system-users", "Welcome to FeatherOS 0.9",
                        "Personalize your user account, hostname, timezone & keyboard"),
      FALSE, FALSE, 0);

  GtkWidget *card = feather_ui_card(10);
  gtk_box_pack_start(GTK_BOX(root), card, TRUE, TRUE, 0);

  GtkWidget *grid = gtk_grid_new();
  gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
  gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
  gtk_box_pack_start(GTK_BOX(card), grid, TRUE, TRUE, 0);

  gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Username:"), 0, 0, 1, 1);
  app.user_entry = gtk_entry_new();
  gtk_entry_set_text(GTK_ENTRY(app.user_entry), "feather");
  gtk_widget_set_hexpand(app.user_entry, TRUE);
  gtk_grid_attach(GTK_GRID(grid), app.user_entry, 1, 0, 1, 1);

  gtk_grid_attach(GTK_GRID(grid), gtk_label_new("New Password:"), 0, 1, 1, 1);
  app.pass_entry = gtk_entry_new();
  gtk_entry_set_visibility(GTK_ENTRY(app.pass_entry), FALSE);
  gtk_entry_set_placeholder_text(GTK_ENTRY(app.pass_entry), "Leave blank to keep 'feather'");
  gtk_grid_attach(GTK_GRID(grid), app.pass_entry, 1, 1, 1, 1);

  gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Hostname:"), 0, 2, 1, 1);
  app.host_entry = gtk_entry_new();
  gtk_entry_set_text(GTK_ENTRY(app.host_entry), "featheros");
  gtk_grid_attach(GTK_GRID(grid), app.host_entry, 1, 2, 1, 1);

  gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Timezone:"), 0, 3, 1, 1);
  app.tz_combo = gtk_combo_box_text_new();
  const char *tzs[] = {"UTC", "America/New_York", "America/Los_Angeles",
                       "Europe/London", "Europe/Berlin", "Asia/Kolkata", "Asia/Tokyo"};
  for (int i = 0; i < 7; i++)
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(app.tz_combo), tzs[i], tzs[i]);
  gtk_combo_box_set_active_id(GTK_COMBO_BOX(app.tz_combo), "UTC");
  gtk_grid_attach(GTK_GRID(grid), app.tz_combo, 1, 3, 1, 1);

  gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Keyboard:"), 0, 4, 1, 1);
  app.kb_combo = gtk_combo_box_text_new();
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(app.kb_combo), "us", "US English (us)");
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(app.kb_combo), "gb", "UK English (gb)");
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(app.kb_combo), "de", "German (de)");
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(app.kb_combo), "fr", "French (fr)");
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(app.kb_combo), "in", "India (in)");
  gtk_combo_box_set_active_id(GTK_COMBO_BOX(app.kb_combo), "us");
  gtk_grid_attach(GTK_GRID(grid), app.kb_combo, 1, 4, 1, 1);

  app.status_lbl = gtk_label_new("");
  gtk_widget_set_halign(app.status_lbl, GTK_ALIGN_START);
  gtk_box_pack_start(GTK_BOX(root), app.status_lbl, FALSE, FALSE, 0);

  GtkWidget *btns = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
  gtk_box_pack_start(GTK_BOX(root), btns, FALSE, FALSE, 0);

  GtkWidget *b_skip = gtk_button_new_with_label("Skip (Use Defaults)");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_skip), "act-btn");
  g_signal_connect(b_skip, "clicked", G_CALLBACK(on_skip), &app);
  gtk_box_pack_start(GTK_BOX(btns), b_skip, FALSE, FALSE, 0);

  GtkWidget *b_fin = gtk_button_new_with_label("Save & Start Desktop");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_fin), "primary-btn");
  g_signal_connect(b_fin, "clicked", G_CALLBACK(on_finish), &app);
  gtk_box_pack_end(GTK_BOX(btns), b_fin, FALSE, FALSE, 0);

  gtk_widget_show_all(app.win);
  gtk_main();
  return 0;
}
