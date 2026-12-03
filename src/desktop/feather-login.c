/*
 * feather-login - FeatherOS Linux Display Manager (GDM / SDDM style)
 *
 * Full-bleed Wayland display manager with:
 *   - Top OS status bar (hostname, live ticking clock, guarded power controls)
 *   - Layered desktop wallpaper background with frosted-glass login card
 *   - Dynamic /etc/passwd user discovery, circular avatar, and session selector
 *   - Password pill with Show/Hide toggle, Caps Lock warning, empty-input guard,
 *     5-attempt cooldown, and real /etc/shadow authentication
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
  GtkWidget *pass_box;
  GtkWidget *pass_entry;
  GtkWidget *eye_btn;
  GtkWidget *unlock_btn;
  GtkWidget *caps_label;
  GtkWidget *session_combo;
  GtkWidget *status_label;
  gboolean pass_visible;
  int fail_count;
  int cooldown_secs;
  guint cooldown_id;
  int authenticated;
} DisplayManager;

/* Returns: 1 = valid, 0 = wrong password, -1 = locked or missing account */
static int verify_credentials(const char *username, const char *password) {
  if (!username || !username[0] || !password)
    return 0;

  struct passwd *pw = getpwnam(username);
  if (!pw)
    return -1;

  struct spwd *sp = getspnam(username);
  const char *hash = (sp && sp->sp_pwdp) ? sp->sp_pwdp : pw->pw_passwd;
  if (!hash || hash[0] == '\0' || hash[0] == '!' || hash[0] == '*')
    return -1;

  char *computed = crypt(password, hash);
  if (!computed)
    return 0;

  return strcmp(computed, hash) == 0 ? 1 : 0;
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

static void set_pass_error_border(DisplayManager *dm, gboolean has_error) {
  GtkStyleContext *ctx = gtk_widget_get_style_context(dm->pass_box);
  if (has_error)
    gtk_style_context_add_class(ctx, "pass-error");
  else
    gtk_style_context_remove_class(ctx, "pass-error");
}

static void update_caps_indicator(DisplayManager *dm) {
  GdkKeymap *km =
      gdk_keymap_get_for_display(gdk_display_get_default());
  gboolean caps = km ? gdk_keymap_get_caps_lock_state(km) : FALSE;
  if (caps) {
    gtk_label_set_text(GTK_LABEL(dm->caps_label), "Caps Lock is ON");
    gtk_widget_show(dm->caps_label);
  } else {
    gtk_widget_hide(dm->caps_label);
  }
}

static gboolean on_key_event(GtkWidget *w, GdkEventKey *ev, gpointer data) {
  (void)w;
  (void)ev;
  update_caps_indicator((DisplayManager *)data);
  return FALSE;
}

static void on_pass_changed(GtkEditable *ed, gpointer data) {
  (void)ed;
  DisplayManager *dm = (DisplayManager *)data;
  set_pass_error_border(dm, FALSE);
  if (dm->cooldown_secs == 0)
    gtk_label_set_text(GTK_LABEL(dm->status_label), "");
}

static void on_toggle_eye(GtkWidget *w, gpointer data) {
  (void)w;
  DisplayManager *dm = (DisplayManager *)data;
  dm->pass_visible = !dm->pass_visible;
  gtk_entry_set_visibility(GTK_ENTRY(dm->pass_entry), dm->pass_visible);
  gtk_button_set_label(GTK_BUTTON(dm->eye_btn),
                       dm->pass_visible ? "Hide" : "Show");
  gtk_widget_grab_focus(dm->pass_entry);
}

static gboolean on_cooldown_tick(gpointer data) {
  DisplayManager *dm = (DisplayManager *)data;
  dm->cooldown_secs--;
  if (dm->cooldown_secs > 0) {
    char msg[64];
    snprintf(msg, sizeof(msg), "Too many attempts — wait %ds",
             dm->cooldown_secs);
    gtk_label_set_text(GTK_LABEL(dm->status_label), msg);
    return G_SOURCE_CONTINUE;
  }
  dm->cooldown_id = 0;
  dm->fail_count = 0;
  gtk_widget_set_sensitive(dm->pass_entry, TRUE);
  gtk_widget_set_sensitive(dm->unlock_btn, TRUE);
  gtk_label_set_text(GTK_LABEL(dm->status_label), "");
  set_pass_error_border(dm, FALSE);
  gtk_widget_grab_focus(dm->pass_entry);
  return G_SOURCE_REMOVE;
}

static void on_user_changed(GtkComboBox *combo, gpointer user_data) {
  DisplayManager *dm = (DisplayManager *)user_data;
  const char *user = gtk_combo_box_get_active_id(combo);
  if (user && user[0]) {
    char initial[2] = {(char)g_ascii_toupper(user[0]), '\0'};
    gtk_label_set_text(GTK_LABEL(dm->avatar_label), initial);
  }
  set_pass_error_border(dm, FALSE);
  gtk_label_set_text(GTK_LABEL(dm->status_label), "");
  gtk_entry_set_text(GTK_ENTRY(dm->pass_entry), "");
  gtk_widget_grab_focus(dm->pass_entry);
}

static void on_authenticate(GtkWidget *widget, gpointer user_data) {
  (void)widget;
  DisplayManager *dm = (DisplayManager *)user_data;
  if (dm->cooldown_secs > 0)
    return;

  const char *user = gtk_combo_box_get_active_id(GTK_COMBO_BOX(dm->user_combo));
  if (!user)
    user = "feather";
  const char *pass = gtk_entry_get_text(GTK_ENTRY(dm->pass_entry));
  const char *session =
      gtk_combo_box_get_active_id(GTK_COMBO_BOX(dm->session_combo));
  if (!session)
    session = "desktop";

  if (!pass || !pass[0]) {
    set_pass_error_border(dm, TRUE);
    gtk_label_set_text(GTK_LABEL(dm->status_label),
                       "Please enter your password");
    gtk_widget_grab_focus(dm->pass_entry);
    return;
  }

  int res = verify_credentials(user, pass);
  if (res == 1) {
    if (write_session_file(user, session)) {
      set_pass_error_border(dm, FALSE);
      gtk_style_context_add_class(
          gtk_widget_get_style_context(dm->status_label), "status-ok");
      gtk_label_set_text(
          GTK_LABEL(dm->status_label),
          strcmp(session, "console") == 0 ? "Opening TTY Console..."
                                          : "Starting Wayland Desktop...");
      gtk_widget_set_sensitive(dm->pass_entry, FALSE);
      gtk_widget_set_sensitive(dm->unlock_btn, FALSE);
      while (gtk_events_pending())
        gtk_main_iteration();
      dm->authenticated = 1;
      gtk_main_quit();
    } else {
      set_pass_error_border(dm, TRUE);
      gtk_label_set_text(
          GTK_LABEL(dm->status_label),
          "Cannot write /run/feather/session — try TTY (Ctrl+Alt+F2)");
    }
  } else if (res == -1) {
    set_pass_error_border(dm, TRUE);
    gtk_label_set_text(GTK_LABEL(dm->status_label),
                       "Account is locked. Select another user.");
    gtk_entry_set_text(GTK_ENTRY(dm->pass_entry), "");
    gtk_widget_grab_focus(dm->pass_entry);
  } else {
    dm->fail_count++;
    set_pass_error_border(dm, TRUE);
    gtk_entry_set_text(GTK_ENTRY(dm->pass_entry), "");
    if (dm->fail_count >= 5) {
      dm->cooldown_secs = 5;
      gtk_widget_set_sensitive(dm->pass_entry, FALSE);
      gtk_widget_set_sensitive(dm->unlock_btn, FALSE);
      gtk_label_set_text(GTK_LABEL(dm->status_label),
                         "Too many attempts — wait 5s");
      dm->cooldown_id = g_timeout_add_seconds(1, on_cooldown_tick, dm);
    } else {
      gtk_label_set_text(GTK_LABEL(dm->status_label),
                         "Incorrect password — try again");
      gtk_widget_grab_focus(dm->pass_entry);
    }
  }
}

typedef struct {
  DisplayManager *dm;
  const char *action;
  GtkWidget *dialog;
} PowerConfirm;

static void on_power_confirm_ok(GtkWidget *w, gpointer data) {
  (void)w;
  PowerConfirm *pc = (PowerConfirm *)data;
  write_session_file("root", pc->action);
  pc->dm->authenticated = 1;
  gtk_widget_destroy(pc->dialog);
  g_free(pc);
  gtk_main_quit();
}

static void on_power_confirm_cancel(GtkWidget *w, gpointer data) {
  (void)w;
  PowerConfirm *pc = (PowerConfirm *)data;
  gtk_widget_destroy(pc->dialog);
  g_free(pc);
}

static gboolean on_power_dialog_key(GtkWidget *w, GdkEventKey *ev,
                                    gpointer data) {
  (void)w;
  if (ev->keyval == GDK_KEY_Escape) {
    on_power_confirm_cancel(NULL, data);
    return TRUE;
  }
  return FALSE;
}

static void show_power_confirm(DisplayManager *dm, const char *action,
                               const char *title_txt, const char *msg_txt,
                               const char *btn_txt) {
  GtkWidget *dlg = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(dlg), title_txt);
  gtk_window_set_transient_for(GTK_WINDOW(dlg), GTK_WINDOW(dm->window));
  gtk_window_set_modal(GTK_WINDOW(dlg), TRUE);
  gtk_window_set_decorated(GTK_WINDOW(dlg), FALSE);
  gtk_window_set_position(GTK_WINDOW(dlg), GTK_WIN_POS_CENTER_ON_PARENT);
  gtk_style_context_add_class(gtk_widget_get_style_context(dlg), "power-dlg");

  PowerConfirm *pc = g_new0(PowerConfirm, 1);
  pc->dm = dm;
  pc->action = action;
  pc->dialog = dlg;

  g_signal_connect(dlg, "key-press-event", G_CALLBACK(on_power_dialog_key), pc);

  GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width(GTK_CONTAINER(vbox), 20);
  gtk_container_add(GTK_CONTAINER(dlg), vbox);

  GtkWidget *t = gtk_label_new(title_txt);
  gtk_widget_set_halign(t, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(t), "sec-title");
  gtk_box_pack_start(GTK_BOX(vbox), t, FALSE, FALSE, 0);

  GtkWidget *m = gtk_label_new(msg_txt);
  gtk_widget_set_halign(m, GTK_ALIGN_START);
  gtk_box_pack_start(GTK_BOX(vbox), m, FALSE, FALSE, 0);

  GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
  gtk_widget_set_halign(row, GTK_ALIGN_END);
  gtk_box_pack_start(GTK_BOX(vbox), row, FALSE, FALSE, 4);

  GtkWidget *cancel = gtk_button_new_with_label("Cancel (Esc)");
  gtk_style_context_add_class(gtk_widget_get_style_context(cancel), "act-btn");
  g_signal_connect(cancel, "clicked", G_CALLBACK(on_power_confirm_cancel), pc);
  gtk_box_pack_start(GTK_BOX(row), cancel, FALSE, FALSE, 0);

  GtkWidget *ok = gtk_button_new_with_label(btn_txt);
  gtk_style_context_add_class(gtk_widget_get_style_context(ok), "danger-btn");
  g_signal_connect(ok, "clicked", G_CALLBACK(on_power_confirm_ok), pc);
  gtk_box_pack_start(GTK_BOX(row), ok, FALSE, FALSE, 0);

  gtk_widget_show_all(dlg);
}

static void on_reboot_clicked(GtkWidget *widget, gpointer user_data) {
  (void)widget;
  show_power_confirm((DisplayManager *)user_data, "reboot", "Restart FeatherOS?",
                     "Are you sure you want to restart the system?", "Restart");
}

static void on_poweroff_clicked(GtkWidget *widget, gpointer user_data) {
  (void)widget;
  show_power_confirm((DisplayManager *)user_data, "poweroff",
                     "Shut Down FeatherOS?",
                     "Are you sure you want to power off the system?",
                     "Shut Down");
}

static gboolean on_delete_event(GtkWidget *widget, GdkEvent *event,
                                gpointer user_data) {
  (void)widget;
  (void)event;
  (void)user_data;
  return TRUE;
}

static void populate_users(DisplayManager *dm) {
  int count = 0;
  gboolean has_feather = FALSE;
  setpwent();
  struct passwd *pw;
  while ((pw = getpwent()) != NULL) {
    if (pw->pw_uid == 0 ||
        (pw->pw_uid >= 1000 && strcmp(pw->pw_name, "nobody") != 0 &&
         pw->pw_shell && strstr(pw->pw_shell, "nologin") == NULL &&
         strstr(pw->pw_shell, "false") == NULL)) {
      gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(dm->user_combo),
                                pw->pw_name, pw->pw_name);
      if (strcmp(pw->pw_name, "feather") == 0)
        has_feather = TRUE;
      count++;
    }
  }
  endpwent();

  if (count == 0) {
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(dm->user_combo), "feather",
                              "feather");
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(dm->user_combo), "root",
                              "root");
    has_feather = TRUE;
  }

  if (has_feather)
    gtk_combo_box_set_active_id(GTK_COMBO_BOX(dm->user_combo), "feather");
  else
    gtk_combo_box_set_active(GTK_COMBO_BOX(dm->user_combo), 0);
}

static void apply_linux_dm_css(void) {
  const char *css = "window {"
                    "  background-image: url('/usr/share/feather/wallpaper.png');"
                    "  background-size: cover;"
                    "  background-position: center;"
                    "}"
                    ".login-card {"
                    "  background-color: rgba(8, 12, 22, 0.74);"
                    "  border: 1px solid rgba(124, 196, 255, 0.24);"
                    "  border-radius: 18px;"
                    "  padding: 30px 38px;"
                    "}"
                    ".power-dlg {"
                    "  background-image: none;"
                    "  background-color: #0e1424;"
                    "  border: 1px solid rgba(124, 196, 255, 0.3);"
                    "  border-radius: 12px;"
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
                    "  background-color: rgba(12, 17, 30, 0.84);"
                    "  border: 1px solid rgba(255, 255, 255, 0.22);"
                    "  border-radius: 22px;"
                    "  padding: 3px 6px 3px 14px;"
                    "}"
                    ".pass-error {"
                    "  border-color: #fb7185;"
                    "}"
                    ".pass-entry {"
                    "  background-color: transparent;"
                    "  background-image: none;"
                    "  color: #ffffff;"
                    "  border: none;"
                    "  box-shadow: none;"
                    "  font-size: 14px;"
                    "  min-width: 210px;"
                    "  min-height: 30px;"
                    "}"
                    ".eye-btn {"
                    "  background-image: none;"
                    "  background-color: transparent;"
                    "  color: #94a3b8;"
                    "  border: none;"
                    "  font-size: 11px;"
                    "  padding: 2px 6px;"
                    "}"
                    ".eye-btn:hover {"
                    "  color: #ffffff;"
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
                    ".caps-warn {"
                    "  color: #fbbf24;"
                    "  font-size: 11px;"
                    "  font-weight: bold;"
                    "}"
                    ".status-label {"
                    "  color: #ff857a;"
                    "  font-size: 12px;"
                    "  min-height: 18px;"
                    "}"
                    ".status-ok {"
                    "  color: #4ade80;"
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
  g_signal_connect(dm.window, "key-press-event", G_CALLBACK(on_key_event), &dm);
  g_signal_connect(dm.window, "key-release-event", G_CALLBACK(on_key_event),
                   &dm);

  GtkWidget *root_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
  gtk_container_add(GTK_CONTAINER(dm.window), root_box);

  /* 1. Top OS Panel Bar */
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
  GtkWidget *center_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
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
  populate_users(&dm);
  g_signal_connect(dm.user_combo, "changed", G_CALLBACK(on_user_changed), &dm);
  gtk_box_pack_start(GTK_BOX(center_box), dm.user_combo, FALSE, FALSE, 0);

  /* Update initial avatar for selected user */
  const char *init_user =
      gtk_combo_box_get_active_id(GTK_COMBO_BOX(dm.user_combo));
  if (init_user && init_user[0]) {
    char ini[2] = {(char)g_ascii_toupper(init_user[0]), '\0'};
    gtk_label_set_text(GTK_LABEL(dm.avatar_label), ini);
  }

  /* Pill-shaped password bar + Show/Hide + Unlock arrow */
  dm.pass_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_widget_set_halign(dm.pass_box, GTK_ALIGN_CENTER);
  gtk_style_context_add_class(gtk_widget_get_style_context(dm.pass_box),
                              "pass-box");
  gtk_box_pack_start(GTK_BOX(center_box), dm.pass_box, FALSE, FALSE, 2);

  dm.pass_entry = gtk_entry_new();
  gtk_entry_set_visibility(GTK_ENTRY(dm.pass_entry), FALSE);
  gtk_entry_set_invisible_char(GTK_ENTRY(dm.pass_entry), 0x2022);
  gtk_entry_set_placeholder_text(GTK_ENTRY(dm.pass_entry), "Password");
  gtk_style_context_add_class(gtk_widget_get_style_context(dm.pass_entry),
                              "pass-entry");
  g_signal_connect(dm.pass_entry, "activate", G_CALLBACK(on_authenticate), &dm);
  g_signal_connect(dm.pass_entry, "changed", G_CALLBACK(on_pass_changed), &dm);
  gtk_box_pack_start(GTK_BOX(dm.pass_box), dm.pass_entry, TRUE, TRUE, 0);

  dm.eye_btn = gtk_button_new_with_label("Show");
  gtk_style_context_add_class(gtk_widget_get_style_context(dm.eye_btn),
                              "eye-btn");
  g_signal_connect(dm.eye_btn, "clicked", G_CALLBACK(on_toggle_eye), &dm);
  gtk_box_pack_start(GTK_BOX(dm.pass_box), dm.eye_btn, FALSE, FALSE, 0);

  dm.unlock_btn = gtk_button_new_with_label("→");
  gtk_style_context_add_class(gtk_widget_get_style_context(dm.unlock_btn),
                              "unlock-btn");
  g_signal_connect(dm.unlock_btn, "clicked", G_CALLBACK(on_authenticate), &dm);
  gtk_box_pack_start(GTK_BOX(dm.pass_box), dm.unlock_btn, FALSE, FALSE, 0);

  dm.caps_label = gtk_label_new("");
  gtk_style_context_add_class(gtk_widget_get_style_context(dm.caps_label),
                              "caps-warn");
  gtk_box_pack_start(GTK_BOX(center_box), dm.caps_label, FALSE, FALSE, 0);

  dm.status_label = gtk_label_new("");
  gtk_style_context_add_class(gtk_widget_get_style_context(dm.status_label),
                              "status-label");
  gtk_box_pack_start(GTK_BOX(center_box), dm.status_label, FALSE, FALSE, 0);

  /* 3. Bottom Bar: Distro Watermark + Session Selector */
  GtkWidget *bottom_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
  gtk_style_context_add_class(gtk_widget_get_style_context(bottom_bar),
                              "bottom-bar");
  gtk_box_pack_end(GTK_BOX(root_box), bottom_bar, FALSE, FALSE, 0);

  GtkWidget *distro_lbl = gtk_label_new("FeatherOS 1.0  •  Linux 7.3.4");
  gtk_style_context_add_class(gtk_widget_get_style_context(distro_lbl),
                              "distro-mark");
  gtk_box_set_center_widget(GTK_BOX(bottom_bar), distro_lbl);

  dm.session_combo = gtk_combo_box_text_new();
  gtk_style_context_add_class(gtk_widget_get_style_context(dm.session_combo),
                              "session-select");
  if (access("/usr/bin/startplasma-wayland", X_OK) == 0) {
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(dm.session_combo), "plasma",
                              "KDE Plasma 6 (Wayland)");
  }
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(dm.session_combo), "desktop",
                            "Feather Lightweight (labwc)");
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(dm.session_combo), "console",
                            "TTY Console");
  gtk_combo_box_set_active_id(
      GTK_COMBO_BOX(dm.session_combo),
      (access("/usr/bin/startplasma-wayland", X_OK) == 0) ? "plasma" : "desktop");
  gtk_box_pack_end(GTK_BOX(bottom_bar), dm.session_combo, FALSE, FALSE, 0);

  gtk_widget_show_all(dm.window);
  update_caps_indicator(&dm);
  gtk_widget_grab_focus(dm.pass_entry);

  gtk_main();
  return dm.authenticated ? 0 : 1;
}
