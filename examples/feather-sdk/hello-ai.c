/*
 * FeatherOS App SDK Example (GTK3/Wayland + Feather AI Socket)
 * Demonstrates feather-theme.h, feather-ui.h, and feather-ai IPC.
 */

#include <gtk/gtk.h>
#include "../../src/desktop/feather-ui.h"
#include <stdio.h>
#include <stdlib.h>

static void on_ask(GtkWidget *w, gpointer data) {
  (void)w;
  GtkLabel *lbl = GTK_LABEL(data);
  FILE *fp = popen("/usr/bin/feather-ai ask 'Say hello to a FeatherOS developer in 1 sentence.' 2>&1", "r");
  if (!fp)
    return;
  GString *s = g_string_new("");
  char buf[256];
  while (fgets(buf, sizeof(buf), fp))
    g_string_append(s, buf);
  pclose(fp);
  gtk_label_set_text(lbl, s->str);
  g_string_free(s, TRUE);
}

int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  feather_apply_theme(NULL);

  GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(win), "FeatherOS SDK Sample");
  gtk_window_set_default_size(GTK_WINDOW(win), 480, 260);
  g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);

  GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width(GTK_CONTAINER(root), 18);
  gtk_container_add(GTK_CONTAINER(win), root);

  gtk_box_pack_start(
      GTK_BOX(root),
      feather_ui_header("applications-development", "FeatherOS App SDK",
                        "Native GTK3 + AI-native IPC sample app"),
      FALSE, FALSE, 0);

  GtkWidget *card = feather_ui_card(8);
  GtkWidget *out = gtk_label_new("Click 'Ask Feather AI' to query featherd.");
  gtk_label_set_line_wrap(GTK_LABEL(out), TRUE);
  gtk_widget_set_halign(out, GTK_ALIGN_START);
  gtk_box_pack_start(GTK_BOX(card), out, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(root), card, TRUE, TRUE, 0);

  GtkWidget *btn = gtk_button_new_with_label("Ask Feather AI");
  gtk_style_context_add_class(gtk_widget_get_style_context(btn), "primary-btn");
  g_signal_connect(btn, "clicked", G_CALLBACK(on_ask), out);
  gtk_box_pack_start(GTK_BOX(root), btn, FALSE, FALSE, 0);

  gtk_widget_show_all(win);
  gtk_main();
  return 0;
}
