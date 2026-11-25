/*
 * feather-power - FeatherOS Power & Session Dialog (GTK3/Wayland)
 *
 * Clean centered Linux session modal: Lock | Log Out | Restart | Shut Down
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>
#include <stdlib.h>

static void run_action(GtkWidget *w, gpointer data) {
  (void)w;
  const char *cmd = (const char *)data;
  gtk_main_quit();
  (void)system(cmd);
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
      "window { background-color: #111627; color: #e6edf7; font-family: 'DejaVu Sans', sans-serif; border: 1px solid #32446e; border-radius: 12px; }"
      ".title { font-size: 16px; font-weight: bold; color: #eef3fc; margin-bottom: 6px; }"
      ".pbtn { background-image: none; background-color: #1b243d; color: #e6edf7; border: 1px solid #30426b; border-radius: 8px; padding: 14px 18px; font-weight: bold; min-width: 105px; }"
      ".pbtn:hover { background-color: #293b66; color: #ffffff; }"
      ".danger { background-color: #3a1d26; border-color: #703344; color: #ffb4bc; }"
      ".danger:hover { background-color: #5c2736; color: #ffffff; }"
      ".cancel { background-image: none; background-color: transparent; color: #8c9cb8; border: none; padding: 6px; }";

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
  gtk_window_set_title(GTK_WINDOW(win), "FeatherOS Session");
  gtk_window_set_decorated(GTK_WINDOW(win), FALSE);
  gtk_window_set_position(GTK_WINDOW(win), GTK_WIN_POS_CENTER);
  g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
  g_signal_connect(win, "key-press-event", G_CALLBACK(on_key_press), NULL);

  GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
  gtk_container_set_border_width(GTK_CONTAINER(vbox), 22);
  gtk_container_add(GTK_CONTAINER(win), vbox);

  GtkWidget *lbl = gtk_label_new("Power & Session");
  gtk_style_context_add_class(gtk_widget_get_style_context(lbl), "title");
  gtk_box_pack_start(GTK_BOX(vbox), lbl, FALSE, FALSE, 0);

  GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
  gtk_box_pack_start(GTK_BOX(vbox), row, FALSE, FALSE, 0);

  GtkWidget *b_lock = gtk_button_new_with_label("Lock");
  GtkWidget *b_out = gtk_button_new_with_label("Log Out");
  GtkWidget *b_reb = gtk_button_new_with_label("Restart");
  GtkWidget *b_off = gtk_button_new_with_label("Shut Down");

  gtk_style_context_add_class(gtk_widget_get_style_context(b_lock), "pbtn");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_out), "pbtn");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_reb), "pbtn");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_off), "pbtn");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_off), "danger");

  g_signal_connect(
      b_lock, "clicked", G_CALLBACK(run_action),
      "swaylock -f -c 0b0f1c -i /usr/share/feather/wallpaper.png >/dev/null 2>&1 &");
  g_signal_connect(b_out, "clicked", G_CALLBACK(run_action), "labwc --exit");
  g_signal_connect(b_reb, "clicked", G_CALLBACK(run_action), "sync; reboot -f");
  g_signal_connect(b_off, "clicked", G_CALLBACK(run_action),
                   "sync; poweroff -f");

  gtk_box_pack_start(GTK_BOX(row), b_lock, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(row), b_out, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(row), b_reb, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(row), b_off, TRUE, TRUE, 0);

  GtkWidget *b_cancel = gtk_button_new_with_label("Cancel (Esc)");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_cancel), "cancel");
  g_signal_connect(b_cancel, "clicked", G_CALLBACK(gtk_main_quit), NULL);
  gtk_box_pack_start(GTK_BOX(vbox), b_cancel, FALSE, FALSE, 0);

  gtk_widget_show_all(win);
  gtk_main();
  return 0;
}
