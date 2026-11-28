/*
 * feather-login - FeatherOS Linux Display Manager (GDM / SDDM style)
 *
 * Full-bleed Wayland display manager with:
 *   - Top OS status bar (distro name, live ticking clock, session & power
 * controls)
 *   - Edge-to-edge desktop wallpaper background (no web-form card)
 *   - Centered circular user avatar, user selector (feather / root),
 *     and single password unlock bar with Enter / arrow submit
 *   - Real Linux /etc/shadow authentication via getspnam() + crypt()
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <crypt.h>
#include <gtk/gtk.h>
#include "feather-theme.h"
#include <pwd.h>
#include <shadow.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define SESSION_FILE "/run/feather/session"

typedef struct {
  GtkWidget *window;
  GtkWidget *clock_label;
  GtkWidget *avatar_label;
  GtkWidget *user_combo;
  GtkWidget *pass_entry;
  GtkWidget *session_combo;
  GtkWidget *status_label;
  int authenticated;
} DisplayManager;

static int verify_credentials(const char *username, const char *password) {
  if (!username || !username[0] || !password)
    return 0;

  struct passwd *pw = getpwnam(username);
  if (!pw)
    return 0;

  struct spwd *sp = getspnam(username);
  const char *hash = (sp && sp->sp_pwdp) ? sp->sp_pwdp : pw->pw_passwd;
  if (!hash || hash[0] == '\0' || hash[0] == '!' || hash[0] == '*')
    return 0;

  char *computed = crypt(password, hash);
  if (!computed)
    return 0;

  return strcmp(computed, hash) == 0;
}

static int write_session_file(const char *username, const char *session) {
  mkdir("/run/feather", 0755);
  FILE *f = fopen(SESSION_FILE, "w");
  if (!f)
    return 0;
  fprintf(f, "FEATHER_USER=%s\nFEATHER_SESSION=%s\n", username, session);
  fclose(f);
  return 1;
}

static gboolean update_clock(gpointer user_data) {
  DisplayManager *dm = (DisplayManager *)user_data;
  time_t now = time(NULL);
  struct tm *tm_info = localtime(&now);
  char buf[64];
  if (tm_info && strftime(buf, sizeof(buf), "%a %b %d   %H:%M", tm_info)) {
    gtk_label_set_text(GTK_LABEL(dm->clock_label), buf);
  }
  return G_SOURCE_CONTINUE;
}

static void on_user_changed(GtkComboBox *combo, gpointer user_data) {
  DisplayManager *dm = (DisplayManager *)user_data;
  const char *user = gtk_combo_box_get_active_id(combo);
  if (user && user[0]) {
    char initial[2] = {(char)g_ascii_toupper(user[0]), '\0'};
    gtk_label_set_text(GTK_LABEL(dm->avatar_label), initial);
  }
  gtk_label_set_text(GTK_LABEL(dm->status_label), "");
  gtk_entry_set_text(GTK_ENTRY(dm->pass_entry), "");
  gtk_widget_grab_focus(dm->pass_entry);
}

static void on_authenticate(GtkWidget *widget, gpointer user_data) {
  (void)widget;
  DisplayManager *dm = (DisplayManager *)user_data;

  const char *user = gtk_combo_box_get_active_id(GTK_COMBO_BOX(dm->user_combo));
  if (!user)
    user = "feather";
  const char *pass = gtk_entry_get_text(GTK_ENTRY(dm->pass_entry));
  const char *session =
      gtk_combo_box_get_active_id(GTK_COMBO_BOX(dm->session_combo));
  if (!session)
    session = "desktop";

  if (verify_credentials(user, pass)) {
    if (write_session_file(user, session)) {
      dm->authenticated = 1;
      gtk_main_quit();
    } else {
      gtk_label_set_text(GTK_LABEL(dm->status_label),
                         "Session error: cannot write /run/feather/session");
    }
  } else {
    gtk_label_set_text(GTK_LABEL(dm->status_label), "Authentication failed");
    gtk_entry_set_text(GTK_ENTRY(dm->pass_entry), "");
    gtk_widget_grab_focus(dm->pass_entry);
  }
}

static void on_reboot_clicked(GtkWidget *widget, gpointer user_data) {
  (void)widget;
  DisplayManager *dm = (DisplayManager *)user_data;
  write_session_file("root", "reboot");
  dm->authenticated = 1;
  gtk_main_quit();
}

static void on_poweroff_clicked(GtkWidget *widget, gpointer user_data) {
  (void)widget;
  DisplayManager *dm = (DisplayManager *)user_data;
  write_session_file("root", "poweroff");
  dm->authenticated = 1;
  gtk_main_quit();
}

static gboolean on_delete_event(GtkWidget *widget, GdkEvent *event,
                                gpointer user_data) {
  (void)widget;
  (void)event;
  (void)user_data;
  return TRUE;
}

static void apply_linux_dm_css(void) {
  const char *css = "window {"
                    "  background-image: url('/usr/share/feather/wallpaper.png');"
                    "  background-size: cover;"
                    "  background-position: center;"
                    "}"
                    ".login-card {"
                    "  background-color: rgba(8, 12, 22, 0.72);"
                    "  border: 1px solid rgba(124, 196, 255, 0.22);"
                    "  border-radius: 18px;"
                    "  padding: 30px 38px;"
                    "}"
                    ".top-bar {"
                    "  background-color: rgba(8, 12, 22, 0.78);"
                    "  border-bottom: 1px solid rgba(148, 163, 184, 0.16);"
                    "  padding: 6px 18px;"
                    "}"
                    ".bar-host {"
                    "  font-size: 12px;"
                    "  font-weight: bold;"
                    "  color: #94a3b8;"
                    "}"
                    ".bar-clock {"
                    "  font-size: 13px;"
                    "  font-weight: bold;"
                    "  color: #eef3fc;"
                    "}"
                    ".bar-btn {"
                    "  background-image: none;"
                    "  background-color: transparent;"
                    "  color: #c5d1e8;"
                    "  border: 1px solid transparent;"
                    "  border-radius: 4px;"
                    "  padding: 2px 10px;"
                    "  font-size: 12px;"
                    "}"
                    ".bar-btn:hover {"
                    "  background-color: rgba(255, 255, 255, 0.10);"
                    "  color: #ffffff;"
                    "}"
                    ".avatar-circle {"
                    "  background-color: rgba(124, 196, 255, 0.14);"
                    "  border: 2px solid rgba(124, 196, 255, 0.45);"
                    "  border-radius: 56px;"
                    "  min-width: 104px;"
                    "  min-height: 104px;"
                    "  font-size: 40px;"
                    "  font-weight: bold;"
                    "  color: #dce9ff;"
                    "}"
                    ".user-select button {"
                    "  background-image: none;"
                    "  background-color: transparent;"
                    "  color: #f3f7ff;"
                    "  border: none;"
                    "  box-shadow: none;"
                    "  font-size: 20px;"
                    "  font-weight: bold;"
                    "  padding: 4px 12px;"
                    "}"
                    ".user-select button:hover {"
                    "  background-color: rgba(255, 255, 255, 0.08);"
                    "  border-radius: 6px;"
                    "}"
                    ".pass-box {"
                    "  background-color: rgba(12, 17, 30, 0.78);"
                    "  border: 1px solid rgba(255, 255, 255, 0.22);"
                    "  border-radius: 22px;"
                    "  padding: 3px 6px 3px 14px;"
                    "}"
                    ".pass-entry {"
                    "  background-color: transparent;"
                    "  background-image: none;"
                    "  color: #ffffff;"
                    "  border: none;"
                    "  box-shadow: none;"
                    "  font-size: 14px;"
                    "  min-width: 230px;"
                    "  min-height: 30px;"
                    "}"
                    ".unlock-btn {"
                    "  background-image: none;"
                    "  background-color: rgba(255, 255, 255, 0.14);"
                    "  color: #ffffff;"
                    "  border: none;"
                    "  border-radius: 16px;"
                    "  min-width: 32px;"
                    "  min-height: 32px;"
                    "  font-size: 15px;"
                    "  font-weight: bold;"
                    "}"
                    ".unlock-btn:hover {"
                    "  background-color: rgba(124, 196, 255, 0.35);"
                    "}"
                    ".status-label {"
                    "  color: #ff857a;"
                    "  font-size: 12px;"
                    "  min-height: 18px;"
                    "}"
                    ".bottom-bar {"
                    "  padding: 12px 22px;"
                    "}"
                    ".distro-mark {"
                    "  color: rgba(200, 214, 240, 0.48);"
                    "  font-size: 12px;"
                    "  font-weight: bold;"
                    "}"
                    ".session-select button {"
                    "  background-image: none;"
                    "  background-color: rgba(255, 255, 255, 0.08);"
                    "  color: #d6e1f5;"
                    "  border: 1px solid rgba(255, 255, 255, 0.14);"
                    "  border-radius: 6px;"
                    "  font-size: 12px;"
                    "  padding: 4px 10px;"
                    "}";

  feather_apply_theme(css);
}

int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  apply_linux_dm_css();

  DisplayManager dm;
  memset(&dm, 0, sizeof(dm));

  dm.window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(dm.window), "FeatherOS Display Manager");
  gtk_window_set_decorated(GTK_WINDOW(dm.window), FALSE);
  gtk_window_fullscreen(GTK_WINDOW(dm.window));
  g_signal_connect(dm.window, "delete-event", G_CALLBACK(on_delete_event), &dm);

  GtkWidget *root_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
  gtk_container_add(GTK_CONTAINER(dm.window), root_box);

  /* 1. Top OS Panel Bar (like GDM / LightDM) */
  GtkWidget *top_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
  gtk_style_context_add_class(gtk_widget_get_style_context(top_bar), "top-bar");
  gtk_box_pack_start(GTK_BOX(root_box), top_bar, FALSE, FALSE, 0);

  GtkWidget *host_lbl = gtk_label_new("featheros");
  gtk_style_context_add_class(gtk_widget_get_style_context(host_lbl),
                              "bar-host");
  gtk_box_pack_start(GTK_BOX(top_bar), host_lbl, FALSE, FALSE, 0);

  dm.clock_label = gtk_label_new("");
  gtk_style_context_add_class(gtk_widget_get_style_context(dm.clock_label),
                              "bar-clock");
  gtk_box_set_center_widget(GTK_BOX(top_bar), dm.clock_label);
  update_clock(&dm);
  g_timeout_add_seconds(1, update_clock, &dm);

  GtkWidget *poweroff_btn = gtk_button_new_with_label("Shut Down");
  gtk_style_context_add_class(gtk_widget_get_style_context(poweroff_btn),
                              "bar-btn");
  g_signal_connect(poweroff_btn, "clicked", G_CALLBACK(on_poweroff_clicked),
                   &dm);
  gtk_box_pack_end(GTK_BOX(top_bar), poweroff_btn, FALSE, FALSE, 0);

  GtkWidget *reboot_btn = gtk_button_new_with_label("Restart");
  gtk_style_context_add_class(gtk_widget_get_style_context(reboot_btn),
                              "bar-btn");
  g_signal_connect(reboot_btn, "clicked", G_CALLBACK(on_reboot_clicked), &dm);
  gtk_box_pack_end(GTK_BOX(top_bar), reboot_btn, FALSE, FALSE, 0);

  /* 2. Center Frosted-Glass Login Card */
  GtkWidget *center_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
  gtk_widget_set_halign(center_box, GTK_ALIGN_CENTER);
  gtk_widget_set_valign(center_box, GTK_ALIGN_CENTER);
  gtk_style_context_add_class(gtk_widget_get_style_context(center_box),
                              "login-card");
  gtk_box_pack_start(GTK_BOX(root_box), center_box, TRUE, TRUE, 0);

  dm.avatar_label = gtk_label_new("F");
  gtk_widget_set_halign(dm.avatar_label, GTK_ALIGN_CENTER);
  gtk_style_context_add_class(gtk_widget_get_style_context(dm.avatar_label),
                              "avatar-circle");
  gtk_box_pack_start(GTK_BOX(center_box), dm.avatar_label, FALSE, FALSE, 4);

  dm.user_combo = gtk_combo_box_text_new();
  gtk_widget_set_halign(dm.user_combo, GTK_ALIGN_CENTER);
  gtk_style_context_add_class(gtk_widget_get_style_context(dm.user_combo),
                              "user-select");
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(dm.user_combo), "feather",
                            "feather");
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(dm.user_combo), "root", "root");
  gtk_combo_box_set_active_id(GTK_COMBO_BOX(dm.user_combo), "feather");
  g_signal_connect(dm.user_combo, "changed", G_CALLBACK(on_user_changed), &dm);
  gtk_box_pack_start(GTK_BOX(center_box), dm.user_combo, FALSE, FALSE, 0);

  /* Pill-shaped password bar + unlock arrow (like GDM/SDDM) */
  GtkWidget *pass_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_widget_set_halign(pass_box, GTK_ALIGN_CENTER);
  gtk_style_context_add_class(gtk_widget_get_style_context(pass_box),
                              "pass-box");
  gtk_box_pack_start(GTK_BOX(center_box), pass_box, FALSE, FALSE, 2);

  dm.pass_entry = gtk_entry_new();
  gtk_entry_set_visibility(GTK_ENTRY(dm.pass_entry), FALSE);
  gtk_entry_set_invisible_char(GTK_ENTRY(dm.pass_entry), 0x2022);
  gtk_entry_set_placeholder_text(GTK_ENTRY(dm.pass_entry), "Password");
  gtk_style_context_add_class(gtk_widget_get_style_context(dm.pass_entry),
                              "pass-entry");
  g_signal_connect(dm.pass_entry, "activate", G_CALLBACK(on_authenticate), &dm);
  gtk_box_pack_start(GTK_BOX(pass_box), dm.pass_entry, TRUE, TRUE, 0);

  GtkWidget *unlock_btn = gtk_button_new_with_label("→");
  gtk_style_context_add_class(gtk_widget_get_style_context(unlock_btn),
                              "unlock-btn");
  g_signal_connect(unlock_btn, "clicked", G_CALLBACK(on_authenticate), &dm);
  gtk_box_pack_start(GTK_BOX(pass_box), unlock_btn, FALSE, FALSE, 0);

  dm.status_label = gtk_label_new("");
  gtk_style_context_add_class(gtk_widget_get_style_context(dm.status_label),
                              "status-label");
  gtk_box_pack_start(GTK_BOX(center_box), dm.status_label, FALSE, FALSE, 0);

  /* 3. Bottom Bar: Subtle Linux Distro Watermark + Session Selector */
  GtkWidget *bottom_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
  gtk_style_context_add_class(gtk_widget_get_style_context(bottom_bar),
                              "bottom-bar");
  gtk_box_pack_end(GTK_BOX(root_box), bottom_bar, FALSE, FALSE, 0);

  GtkWidget *distro_lbl = gtk_label_new("FeatherOS 0.4  •  Linux 7.3.4");
  gtk_style_context_add_class(gtk_widget_get_style_context(distro_lbl),
                              "distro-mark");
  gtk_box_set_center_widget(GTK_BOX(bottom_bar), distro_lbl);

  dm.session_combo = gtk_combo_box_text_new();
  gtk_style_context_add_class(gtk_widget_get_style_context(dm.session_combo),
                              "session-select");
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(dm.session_combo), "desktop",
                            "Wayland Desktop");
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(dm.session_combo), "console",
                            "TTY Console");
  gtk_combo_box_set_active_id(GTK_COMBO_BOX(dm.session_combo), "desktop");
  gtk_box_pack_end(GTK_BOX(bottom_bar), dm.session_combo, FALSE, FALSE, 0);

  gtk_widget_show_all(dm.window);
  gtk_widget_grab_focus(dm.pass_entry);

  gtk_main();
  return dm.authenticated ? 0 : 1;
}
