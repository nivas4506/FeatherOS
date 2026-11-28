/*
 * feather-theme.h - FeatherOS v0.4 Unified Design System (GTK3/Wayland)
 *
 * Centralizes typography, color tokens, surface hierarchy, and component
 * styles across all native FeatherOS desktop applications.
 */

#ifndef FEATHER_THEME_H
#define FEATHER_THEME_H

#include <gtk/gtk.h>

static inline void feather_apply_theme(const char *extra_css) {
  static const char *base_css =
      "window {"
      "  background-color: #080c16;"
      "  color: #e6edf7;"
      "  font-family: 'Inter', 'DejaVu Sans', sans-serif;"
      "  font-size: 13px;"
      "}"
      ".display-title, .hero-title, .title-lbl {"
      "  font-size: 21px;"
      "  font-weight: bold;"
      "  color: #ffffff;"
      "}"
      ".sec-title {"
      "  font-size: 15px;"
      "  font-weight: bold;"
      "  color: #7cc4ff;"
      "  margin-bottom: 4px;"
      "}"
      ".sub-lbl, .hero-sub, .tile-desc {"
      "  font-size: 11.5px;"
      "  color: #94a3b8;"
      "}"
      ".card {"
      "  background-color: #11192c;"
      "  border: 1px solid rgba(148, 163, 184, 0.16);"
      "  border-radius: 10px;"
      "  padding: 14px;"
      "}"
      ".act-btn, .sec-btn {"
      "  background-image: none;"
      "  background-color: #18233c;"
      "  color: #e2ebfa;"
      "  border: 1px solid rgba(124, 196, 255, 0.22);"
      "  border-radius: 8px;"
      "  padding: 7px 14px;"
      "  font-weight: bold;"
      "}"
      ".act-btn:hover, .sec-btn:hover {"
      "  background-color: #23355b;"
      "  border-color: rgba(124, 196, 255, 0.45);"
      "  color: #ffffff;"
      "}"
      ".primary-btn, .close-btn {"
      "  background-image: none;"
      "  background-color: #2563eb;"
      "  color: #ffffff;"
      "  border: 1px solid #3b82f6;"
      "  border-radius: 8px;"
      "  padding: 8px 18px;"
      "  font-weight: bold;"
      "}"
      ".primary-btn:hover, .close-btn:hover {"
      "  background-color: #1d4ed8;"
      "}"
      ".primary-btn:disabled {"
      "  background-color: #182238;"
      "  color: #5b6d91;"
      "  border-color: #24314f;"
      "}"
      ".danger, .danger-btn {"
      "  background-image: none;"
      "  background-color: #3a1924;"
      "  border: 1px solid #7f293f;"
      "  color: #ffb4bc;"
      "  border-radius: 8px;"
      "}"
      ".danger:hover, .danger-btn:hover {"
      "  background-color: #592234;"
      "  color: #ffffff;"
      "}"
      ".pill-badge {"
      "  background-color: rgba(56, 189, 248, 0.14);"
      "  border: 1px solid rgba(56, 189, 248, 0.32);"
      "  border-radius: 999px;"
      "  padding: 2px 10px;"
      "  font-size: 11px;"
      "  font-weight: bold;"
      "  color: #7cc4ff;"
      "}"
      ".mono, .sys-pill, textview, textview text {"
      "  font-family: 'JetBrains Mono', 'DejaVu Sans Mono', monospace;"
      "  font-size: 11.5px;"
      "  color: #c7d5f0;"
      "}"
      "textview, textview text {"
      "  background-color: #090e1b;"
      "}"
      "entry {"
      "  background-color: #0b1120;"
      "  color: #f1f5f9;"
      "  border: 1px solid rgba(148, 163, 184, 0.22);"
      "  border-radius: 8px;"
      "  padding: 6px 10px;"
      "}"
      "entry:focus {"
      "  border-color: #3b82f6;"
      "}";

  GtkCssProvider *p = gtk_css_provider_new();
  if (extra_css && extra_css[0]) {
    gchar *combined = g_strconcat(base_css, "\n", extra_css, NULL);
    gtk_css_provider_load_from_data(p, combined, -1, NULL);
    g_free(combined);
  } else {
    gtk_css_provider_load_from_data(p, base_css, -1, NULL);
  }
  gtk_style_context_add_provider_for_screen(
      gdk_screen_get_default(), GTK_STYLE_PROVIDER(p),
      GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  g_object_unref(p);
}

#endif /* FEATHER_THEME_H */
