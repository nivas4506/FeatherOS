/*
 * feather-ui.h - FeatherOS v0.4 Reusable GTK3 UI Component Constructors
 *
 * Complements feather-theme.h with consistent, token-driven widget builders.
 */

#ifndef FEATHER_UI_H
#define FEATHER_UI_H

#include "feather-theme.h"

static inline GtkWidget *feather_ui_header(const char *icon_name,
                                           const char *title_text,
                                           const char *subtitle_text) {
  GtkWidget *hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
  if (icon_name && icon_name[0]) {
    GtkWidget *img =
        gtk_image_new_from_icon_name(icon_name, GTK_ICON_SIZE_DIALOG);
    gtk_box_pack_start(GTK_BOX(hdr), img, FALSE, FALSE, 0);
  }
  GtkWidget *col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
  gtk_box_pack_start(GTK_BOX(hdr), col, TRUE, TRUE, 0);

  GtkWidget *t = gtk_label_new(title_text);
  gtk_widget_set_halign(t, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(t), "display-title");
  gtk_box_pack_start(GTK_BOX(col), t, FALSE, FALSE, 0);

  if (subtitle_text && subtitle_text[0]) {
    GtkWidget *s = gtk_label_new(subtitle_text);
    gtk_widget_set_halign(s, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(s), "sub-lbl");
    gtk_box_pack_start(GTK_BOX(col), s, FALSE, FALSE, 0);
  }
  return hdr;
}

static inline GtkWidget *feather_ui_card(gint spacing) {
  GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, spacing);
  gtk_style_context_add_class(gtk_widget_get_style_context(card), "card");
  return card;
}

static inline GtkWidget *feather_ui_badge(const char *text,
                                          const char *extra_class) {
  GtkWidget *lbl = gtk_label_new(text);
  gtk_style_context_add_class(gtk_widget_get_style_context(lbl), "pill-badge");
  if (extra_class && extra_class[0]) {
    gtk_style_context_add_class(gtk_widget_get_style_context(lbl),
                                extra_class);
  }
  return lbl;
}

static inline GtkWidget *feather_ui_log_view(GtkTextBuffer **out_buf) {
  GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                 GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
  GtkWidget *tv = gtk_text_view_new();
  gtk_text_view_set_editable(GTK_TEXT_VIEW(tv), FALSE);
  gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(tv), GTK_WRAP_WORD_CHAR);
  if (out_buf)
    *out_buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv));
  gtk_container_add(GTK_CONTAINER(scroll), tv);
  return scroll;
}

#endif /* FEATHER_UI_H */
