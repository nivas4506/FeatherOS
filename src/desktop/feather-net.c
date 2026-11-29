/*
 * feather-net - FeatherOS Network & Wi-Fi Manager (GTK3/Wayland)
 *
 * Waybar NET popup for interface status, routing/DNS inspection,
 * DHCP lease renewal, connectivity testing, and iwctl Wi-Fi connect.
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>
#include "feather-ui.h"
#include <stdio.h>
#include <stdlib.h>

typedef struct {
  GtkWidget *info_lbl;
  GtkWidget *wifi_lbl;
  GtkWidget *ssid_entry;
  GtkWidget *psk_entry;
  GtkWidget *status_lbl;
} NetState;

static char *read_cmd(const char *cmd) {
  FILE *fp = popen(cmd, "r");
  if (!fp)
    return g_strdup("(unavailable)");
  GString *s = g_string_new("");
  char buf[256];
  while (fgets(buf, sizeof(buf), fp))
    g_string_append(s, buf);
  pclose(fp);
  if (s->len == 0)
    g_string_append(s, "(none)");
  return g_string_free(s, FALSE);
}

static void refresh_net(NetState *st) {
  char *info = read_cmd(
      "echo 'Interfaces:'; ip -brief addr show 2>&1; "
      "echo ''; echo 'Default Route:'; ip route show default 2>&1; "
      "echo ''; echo 'DNS (/etc/resolv.conf):'; cat /etc/resolv.conf 2>/dev/null");
  gtk_label_set_text(GTK_LABEL(st->info_lbl), info);
  g_free(info);

  char *wifi = read_cmd(
      "if [ -d /sys/class/net/wlan0 ]; then "
      "iwctl station wlan0 get-networks 2>/dev/null | head -n 12 || echo 'iwd ready (wlan0)'; "
      "else echo 'No Wi-Fi adapter detected (QEMU uses wired VirtIO-Net eth0)'; fi");
  gtk_label_set_text(GTK_LABEL(st->wifi_lbl), wifi);
  g_free(wifi);
}

static void on_refresh(GtkWidget *w, gpointer data) {
  (void)w;
  NetState *st = (NetState *)data;
  refresh_net(st);
  gtk_label_set_text(GTK_LABEL(st->status_lbl), "Network status refreshed.");
}

static void on_renew_dhcp(GtkWidget *w, gpointer data) {
  (void)w;
  NetState *st = (NetState *)data;
  int rc = system("udhcpc -i eth0 -n -q >/dev/null 2>&1");
  refresh_net(st);
  gtk_label_set_text(
      GTK_LABEL(st->status_lbl),
      rc == 0 ? "DHCP lease renewed on eth0."
              : "DHCP renewal returned non-zero (check link).");
}

static void on_ping_test(GtkWidget *w, gpointer data) {
  (void)w;
  NetState *st = (NetState *)data;
  int rc = system("ping -c 1 -W 2 1.1.1.1 >/dev/null 2>&1");
  gtk_label_set_text(
      GTK_LABEL(st->status_lbl),
      rc == 0 ? "Internet reachable (1.1.1.1 responded)."
              : "No route to 1.1.1.1 (offline or firewall blocked).");
}

static void on_wifi_scan(GtkWidget *w, gpointer data) {
  (void)w;
  NetState *st = (NetState *)data;
  (void)system("iwctl station wlan0 scan >/dev/null 2>&1");
  refresh_net(st);
  gtk_label_set_text(GTK_LABEL(st->status_lbl), "Wi-Fi scan completed.");
}

static void on_wifi_connect(GtkWidget *w, gpointer data) {
  (void)w;
  NetState *st = (NetState *)data;
  const char *ssid = gtk_entry_get_text(GTK_ENTRY(st->ssid_entry));
  const char *psk = gtk_entry_get_text(GTK_ENTRY(st->psk_entry));
  if (!ssid || !ssid[0]) {
    gtk_label_set_text(GTK_LABEL(st->status_lbl), "Enter a Wi-Fi SSID.");
    return;
  }
  char cmd[512];
  if (psk && psk[0]) {
    snprintf(cmd, sizeof(cmd),
             "iwctl --passphrase '%s' station wlan0 connect '%s' >/dev/null 2>&1",
             psk, ssid);
  } else {
    snprintf(cmd, sizeof(cmd),
             "iwctl station wlan0 connect '%s' >/dev/null 2>&1", ssid);
  }
  int rc = system(cmd);
  refresh_net(st);
  gtk_label_set_text(
      GTK_LABEL(st->status_lbl),
      rc == 0 ? "Connected to Wi-Fi network."
              : "Wi-Fi connect failed (check SSID/passphrase or adapter).");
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

int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  feather_apply_theme(NULL);

  NetState *st = g_new0(NetState, 1);

  GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(win), "Network & Wi-Fi Manager");
  gtk_window_set_default_size(GTK_WINDOW(win), 600, 520);
  gtk_window_set_position(GTK_WINDOW(win), GTK_WIN_POS_CENTER);
  g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
  g_signal_connect(win, "key-press-event", G_CALLBACK(on_key_press), NULL);

  GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
  gtk_container_set_border_width(GTK_CONTAINER(root), 18);
  gtk_container_add(GTK_CONTAINER(win), root);

  gtk_box_pack_start(
      GTK_BOX(root),
      feather_ui_header("network-wired", "Network & Wi-Fi Manager",
                        "Live interfaces, routing, DNS, DHCP, and iwctl Wi-Fi"),
      FALSE, FALSE, 0);

  GtkWidget *card = feather_ui_card(6);
  gtk_box_pack_start(GTK_BOX(root), card, TRUE, TRUE, 0);

  st->info_lbl = gtk_label_new("");
  gtk_widget_set_halign(st->info_lbl, GTK_ALIGN_START);
  gtk_widget_set_valign(st->info_lbl, GTK_ALIGN_START);
  gtk_label_set_selectable(GTK_LABEL(st->info_lbl), TRUE);
  gtk_style_context_add_class(gtk_widget_get_style_context(st->info_lbl),
                              "mono");
  gtk_box_pack_start(GTK_BOX(card), st->info_lbl, TRUE, TRUE, 0);

  /* Wi-Fi Section */
  GtkWidget *wcard = feather_ui_card(8);
  gtk_box_pack_start(GTK_BOX(root), wcard, FALSE, FALSE, 0);

  GtkWidget *wt = gtk_label_new("Wi-Fi (iwd / iwctl)");
  gtk_widget_set_halign(wt, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(wt), "sec-title");
  gtk_box_pack_start(GTK_BOX(wcard), wt, FALSE, FALSE, 0);

  st->wifi_lbl = gtk_label_new("");
  gtk_widget_set_halign(st->wifi_lbl, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(st->wifi_lbl),
                              "mono");
  gtk_box_pack_start(GTK_BOX(wcard), st->wifi_lbl, FALSE, FALSE, 0);

  GtkWidget *wrow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_box_pack_start(GTK_BOX(wcard), wrow, FALSE, FALSE, 0);

  st->ssid_entry = gtk_entry_new();
  gtk_entry_set_placeholder_text(GTK_ENTRY(st->ssid_entry), "SSID...");
  gtk_box_pack_start(GTK_BOX(wrow), st->ssid_entry, TRUE, TRUE, 0);

  st->psk_entry = gtk_entry_new();
  gtk_entry_set_visibility(GTK_ENTRY(st->psk_entry), FALSE);
  gtk_entry_set_placeholder_text(GTK_ENTRY(st->psk_entry), "Passphrase...");
  gtk_box_pack_start(GTK_BOX(wrow), st->psk_entry, TRUE, TRUE, 0);

  GtkWidget *b_scan = gtk_button_new_with_label("Scan");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_scan), "act-btn");
  g_signal_connect(b_scan, "clicked", G_CALLBACK(on_wifi_scan), st);
  gtk_box_pack_start(GTK_BOX(wrow), b_scan, FALSE, FALSE, 0);

  GtkWidget *b_conn = gtk_button_new_with_label("Connect");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_conn),
                              "primary-btn");
  g_signal_connect(b_conn, "clicked", G_CALLBACK(on_wifi_connect), st);
  gtk_box_pack_start(GTK_BOX(wrow), b_conn, FALSE, FALSE, 0);

  /* Wired & Action Row */
  GtkWidget *btn_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_box_pack_start(GTK_BOX(root), btn_row, FALSE, FALSE, 0);

  GtkWidget *b_dhcp = gtk_button_new_with_label("Renew DHCP (eth0)");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_dhcp),
                              "primary-btn");
  g_signal_connect(b_dhcp, "clicked", G_CALLBACK(on_renew_dhcp), st);
  gtk_box_pack_start(GTK_BOX(btn_row), b_dhcp, FALSE, FALSE, 0);

  GtkWidget *b_ping = gtk_button_new_with_label("Test Internet");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_ping), "act-btn");
  g_signal_connect(b_ping, "clicked", G_CALLBACK(on_ping_test), st);
  gtk_box_pack_start(GTK_BOX(btn_row), b_ping, FALSE, FALSE, 0);

  GtkWidget *b_ref = gtk_button_new_with_label("Refresh");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_ref), "act-btn");
  g_signal_connect(b_ref, "clicked", G_CALLBACK(on_refresh), st);
  gtk_box_pack_start(GTK_BOX(btn_row), b_ref, FALSE, FALSE, 0);

  GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
  gtk_box_pack_start(GTK_BOX(btn_row), spacer, TRUE, TRUE, 0);

  GtkWidget *b_close = gtk_button_new_with_label("Close");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_close), "act-btn");
  g_signal_connect(b_close, "clicked", G_CALLBACK(gtk_main_quit), NULL);
  gtk_box_pack_start(GTK_BOX(btn_row), b_close, FALSE, FALSE, 0);

  st->status_lbl = gtk_label_new("Press Esc to close.");
  gtk_widget_set_halign(st->status_lbl, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(st->status_lbl),
                              "sub-lbl");
  gtk_box_pack_start(GTK_BOX(root), st->status_lbl, FALSE, FALSE, 0);

  refresh_net(st);
  gtk_widget_show_all(win);
  gtk_main();
  return 0;
}
