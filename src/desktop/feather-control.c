/*
 * feather-control.c - FeatherOS v0.8 Quick Control Center & Notification History
 * Provides quick hardware/desktop toggles (Wi-Fi, Bluetooth, DND, Night Light,
 * Screenshot, AI HUD), Volume/Brightness sliders, and mako notification history.
 */
#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "feather-ui.h"

typedef struct {
  GtkWidget *win;
  GtkTextBuffer *notif_buf;
  GtkWidget *status_lbl;
} ControlApp;

static char *read_cmd(const char *cmd) {
  FILE *fp = popen(cmd, "r");
  if (!fp)
    return g_strdup("");
  GString *s = g_string_new("");
  char buf[256];
  while (fgets(buf, sizeof(buf), fp))
    g_string_append(s, buf);
  pclose(fp);
  return g_string_free(s, FALSE);
}

static void refresh_notifs(ControlApp *app) {
  char *hist = read_cmd("makoctl history 2>/dev/null || echo 'No notifications recorded.'");
  g_strstrip(hist);
  if (!hist[0]) {
    g_free(hist);
    hist = g_strdup("No recent notifications.");
  }
  gtk_text_buffer_set_text(app->notif_buf, hist, -1);
  g_free(hist);
}

static void on_toggle_cmd(GtkWidget *w, gpointer data) {
  ControlApp *app = (ControlApp *)data;
  const char *cmd = (const char *)g_object_get_data(G_OBJECT(w), "cmd");
  const char *msg = (const char *)g_object_get_data(G_OBJECT(w), "msg");
  if (cmd)
    (void)system(cmd);
  if (msg)
    gtk_label_set_text(GTK_LABEL(app->status_lbl), msg);
  refresh_notifs(app);
}

static void on_vol_changed(GtkRange *r, gpointer data) {
  (void)data;
  int v = (int)gtk_range_get_value(r);
  char cmd[128];
  snprintf(cmd, sizeof(cmd), "pamixer --set-volume %d >/dev/null 2>&1", v);
  (void)system(cmd);
}

static void on_bright_changed(GtkRange *r, gpointer data) {
  (void)data;
  int v = (int)gtk_range_get_value(r);
  char cmd[128];
  snprintf(cmd, sizeof(cmd), "brightnessctl set %d%% >/dev/null 2>&1", v);
  (void)system(cmd);
}

static void on_clear_notifs(GtkWidget *w, gpointer data) {
  (void)w;
  ControlApp *app = (ControlApp *)data;
  (void)system("makoctl dismiss -a >/dev/null 2>&1");
  gtk_label_set_text(GTK_LABEL(app->status_lbl), "Cleared active notifications.");
  refresh_notifs(app);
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

static GtkWidget *make_quick_btn(const char *label, const char *cmd,
                                 const char *msg, ControlApp *app) {
  GtkWidget *b = gtk_button_new_with_label(label);
  gtk_style_context_add_class(gtk_widget_get_style_context(b), "act-btn");
  g_object_set_data(G_OBJECT(b), "cmd", (gpointer)cmd);
  g_object_set_data(G_OBJECT(b), "msg", (gpointer)msg);
  g_signal_connect(b, "clicked", G_CALLBACK(on_toggle_cmd), app);
  return b;
}

int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  const char *css =
      "window { border: 1px solid rgba(124, 196, 255, 0.3); border-radius: 12px; }"
      ".sec-hdr { font-size: 13px; font-weight: bold; color: #7cc4ff; }";
  feather_apply_theme(css);

  ControlApp app;
  memset(&app, 0, sizeof(app));

  app.win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(app.win), "FeatherOS Control Center");
  gtk_window_set_default_size(GTK_WINDOW(app.win), 380, 470);
  gtk_window_set_position(GTK_WINDOW(app.win), GTK_WIN_POS_CENTER);
  g_signal_connect(app.win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
  g_signal_connect(app.win, "key-press-event", G_CALLBACK(on_key_press), &app);

  GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
  gtk_container_set_border_width(GTK_CONTAINER(root), 14);
  gtk_container_add(GTK_CONTAINER(app.win), root);

  gtk_box_pack_start(
      GTK_BOX(root),
      feather_ui_header("preferences-system", "Control Center",
                        "Quick toggles, sliders & notification history"),
      FALSE, FALSE, 0);

  /* Quick Toggles 2x3 Grid */
  GtkWidget *grid = gtk_grid_new();
  gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
  gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
  gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
  gtk_box_pack_start(GTK_BOX(root), grid, FALSE, FALSE, 0);

  gtk_grid_attach(GTK_GRID(grid),
                  make_quick_btn("Wi-Fi / Net", "feather-net >/dev/null 2>&1 &",
                                 "Opened Network Manager", &app),
                  0, 0, 1, 1);
  gtk_grid_attach(GTK_GRID(grid),
                  make_quick_btn("Bluetooth",
                                 "sh -c 'bluetoothctl power on >/dev/null 2>&1 || feather-settings >/dev/null 2>&1 &'",
                                 "Bluetooth power toggled", &app),
                  1, 0, 1, 1);
  gtk_grid_attach(GTK_GRID(grid),
                  make_quick_btn("Do Not Disturb",
                                 "makoctl mode -t do-not-disturb >/dev/null 2>&1",
                                 "Toggled Do Not Disturb", &app),
                  0, 1, 1, 1);
  gtk_grid_attach(GTK_GRID(grid),
                  make_quick_btn("Night Light",
                                 "sh -c 'pkill -x wlsunset || (wlsunset -t 4000 -T 6500 >/dev/null 2>&1 &)'",
                                 "Toggled Night Light (wlsunset)", &app),
                  1, 1, 1, 1);
  gtk_grid_attach(GTK_GRID(grid),
                  make_quick_btn("Screenshot", "feather-screenshot full >/dev/null 2>&1 &",
                                 "Captured screenshot", &app),
                  0, 2, 1, 1);
  gtk_grid_attach(GTK_GRID(grid),
                  make_quick_btn("AI Overlay", "feather-hud >/dev/null 2>&1 &",
                                 "Launched AI Overlay", &app),
                  1, 2, 1, 1);

  /* Volume & Brightness Sliders */
  GtkWidget *sliders = feather_ui_card(6);
  gtk_box_pack_start(GTK_BOX(root), sliders, FALSE, FALSE, 0);

  GtkWidget *vlbl = gtk_label_new("Volume");
  gtk_widget_set_halign(vlbl, GTK_ALIGN_START);
  gtk_box_pack_start(GTK_BOX(sliders), vlbl, FALSE, FALSE, 0);
  GtkWidget *vscale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 5);
  char *vstr = read_cmd("pamixer --get-volume 2>/dev/null || echo 70");
  gtk_range_set_value(GTK_RANGE(vscale), atoi(vstr) > 0 ? atoi(vstr) : 70);
  g_free(vstr);
  g_signal_connect(vscale, "value-changed", G_CALLBACK(on_vol_changed), &app);
  gtk_box_pack_start(GTK_BOX(sliders), vscale, FALSE, FALSE, 0);

  GtkWidget *blbl = gtk_label_new("Brightness");
  gtk_widget_set_halign(blbl, GTK_ALIGN_START);
  gtk_box_pack_start(GTK_BOX(sliders), blbl, FALSE, FALSE, 0);
  GtkWidget *bscale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 10, 100, 5);
  gtk_range_set_value(GTK_RANGE(bscale), 80);
  g_signal_connect(bscale, "value-changed", G_CALLBACK(on_bright_changed), &app);
  gtk_box_pack_start(GTK_BOX(sliders), bscale, FALSE, FALSE, 0);

  /* Notification History */
  GtkWidget *nhdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  GtkWidget *nlbl = gtk_label_new("Notification History");
  gtk_style_context_add_class(gtk_widget_get_style_context(nlbl), "sec-hdr");
  gtk_widget_set_halign(nlbl, GTK_ALIGN_START);
  gtk_box_pack_start(GTK_BOX(nhdr), nlbl, TRUE, TRUE, 0);

  GtkWidget *clr_btn = gtk_button_new_with_label("Clear All");
  gtk_style_context_add_class(gtk_widget_get_style_context(clr_btn), "act-btn");
  g_signal_connect(clr_btn, "clicked", G_CALLBACK(on_clear_notifs), &app);
  gtk_box_pack_end(GTK_BOX(nhdr), clr_btn, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(root), nhdr, FALSE, FALSE, 0);

  GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                 GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
  GtkWidget *tv = gtk_text_view_new();
  gtk_text_view_set_editable(GTK_TEXT_VIEW(tv), FALSE);
  gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(tv), GTK_WRAP_WORD_CHAR);
  app.notif_buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv));
  gtk_container_add(GTK_CONTAINER(scroll), tv);
  gtk_box_pack_start(GTK_BOX(root), scroll, TRUE, TRUE, 0);
  refresh_notifs(&app);

  app.status_lbl = gtk_label_new("Press Esc to close");
  gtk_widget_set_halign(app.status_lbl, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(app.status_lbl), "dim-label");
  gtk_box_pack_start(GTK_BOX(root), app.status_lbl, FALSE, FALSE, 0);

  gtk_widget_show_all(app.win);
  gtk_main();
  return 0;
}
