/*
 * feather-auth - FeatherOS Privilege Escalation Prompt (GTK3/Wayland)
 *
 * Polkit-style authentication dialog for non-root users in wheel:
 *   - If already root (euid == 0), executes command immediately.
 *   - Otherwise prompts for user password, verifies against /etc/shadow,
 *     and executes the target command with root privileges.
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <crypt.h>
#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>
#include "feather-ui.h"
#include <pwd.h>
#include <shadow.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct {
  GtkWidget *win;
  GtkWidget *pass_entry;
  GtkWidget *status_lbl;
  const char *username;
  char **cmd_argv;
  int exit_code;
} AuthState;

static int verify_user_pass(const char *username, const char *password) {
  if (!username || !password || !password[0])
    return 0;
  struct passwd *pw = getpwnam(username);
  if (!pw)
    return 0;
  struct spwd *sp = getspnam(username);
  const char *hash = (sp && sp->sp_pwdp) ? sp->sp_pwdp : pw->pw_passwd;
  if (!hash || hash[0] == '\0' || hash[0] == '!' || hash[0] == '*')
    return 0;
  char *computed = crypt(password, hash);
  return (computed && strcmp(computed, hash) == 0);
}

static void on_auth_submit(GtkWidget *w, gpointer data) {
  (void)w;
  AuthState *st = (AuthState *)data;
  const char *pass = gtk_entry_get_text(GTK_ENTRY(st->pass_entry));
  if (!pass || !pass[0]) {
    gtk_label_set_text(GTK_LABEL(st->status_lbl), "Please enter your password.");
    return;
  }
  if (!verify_user_pass(st->username, pass)) {
    gtk_label_set_text(GTK_LABEL(st->status_lbl), "Incorrect password.");
    gtk_entry_set_text(GTK_ENTRY(st->pass_entry), "");
    gtk_widget_grab_focus(st->pass_entry);
    return;
  }
  if (setgid(0) != 0 || setuid(0) != 0) {
    gtk_label_set_text(GTK_LABEL(st->status_lbl),
                       "Privilege elevation failed (missing setuid bit).");
    return;
  }
  gtk_widget_destroy(st->win);
  while (gtk_events_pending())
    gtk_main_iteration();
  execvp(st->cmd_argv[0], st->cmd_argv);
  perror("execvp");
  _exit(127);
}

static gboolean on_key_press(GtkWidget *w, GdkEventKey *ev, gpointer data) {
  (void)w;
  AuthState *st = (AuthState *)data;
  if (ev->keyval == GDK_KEY_Escape) {
    st->exit_code = 126;
    gtk_main_quit();
    return TRUE;
  }
  return FALSE;
}

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "Usage: feather-auth <command> [args...]\n");
    return 1;
  }

  if (geteuid() == 0 && getuid() == 0) {
    execvp(argv[1], &argv[1]);
    perror("execvp");
    return 127;
  }

  gtk_init(&argc, &argv);
  feather_apply_theme(NULL);

  struct passwd *pw = getpwuid(getuid());
  const char *uname = (pw && pw->pw_name) ? pw->pw_name : "feather";

  AuthState st;
  memset(&st, 0, sizeof(st));
  st.username = uname;
  st.cmd_argv = &argv[1];
  st.exit_code = 126;

  st.win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(st.win), "Authentication Required");
  gtk_window_set_default_size(GTK_WINDOW(st.win), 420, 220);
  gtk_window_set_position(GTK_WINDOW(st.win), GTK_WIN_POS_CENTER);
  g_signal_connect(st.win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
  g_signal_connect(st.win, "key-press-event", G_CALLBACK(on_key_press), &st);

  GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width(GTK_CONTAINER(root), 18);
  gtk_container_add(GTK_CONTAINER(st.win), root);

  char sub[256];
  snprintf(sub, sizeof(sub), "Authenticate as %s to run: %s", uname, argv[1]);
  gtk_box_pack_start(
      GTK_BOX(root),
      feather_ui_header("dialog-password", "Authentication Required", sub),
      FALSE, FALSE, 0);

  st.pass_entry = gtk_entry_new();
  gtk_entry_set_visibility(GTK_ENTRY(st.pass_entry), FALSE);
  gtk_entry_set_placeholder_text(GTK_ENTRY(st.pass_entry), "Password...");
  g_signal_connect(st.pass_entry, "activate", G_CALLBACK(on_auth_submit), &st);
  gtk_box_pack_start(GTK_BOX(root), st.pass_entry, FALSE, FALSE, 0);

  st.status_lbl = gtk_label_new("");
  gtk_widget_set_halign(st.status_lbl, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(st.status_lbl),
                              "sub-lbl");
  gtk_box_pack_start(GTK_BOX(root), st.status_lbl, FALSE, FALSE, 0);

  GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_widget_set_halign(row, GTK_ALIGN_END);
  gtk_box_pack_start(GTK_BOX(root), row, FALSE, FALSE, 0);

  GtkWidget *b_cancel = gtk_button_new_with_label("Cancel");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_cancel), "act-btn");
  g_signal_connect(b_cancel, "clicked", G_CALLBACK(gtk_main_quit), NULL);
  gtk_box_pack_start(GTK_BOX(row), b_cancel, FALSE, FALSE, 0);

  GtkWidget *b_ok = gtk_button_new_with_label("Authenticate");
  gtk_style_context_add_class(gtk_widget_get_style_context(b_ok), "primary-btn");
  g_signal_connect(b_ok, "clicked", G_CALLBACK(on_auth_submit), &st);
  gtk_box_pack_start(GTK_BOX(row), b_ok, FALSE, FALSE, 0);

  gtk_widget_show_all(st.win);
  gtk_widget_grab_focus(st.pass_entry);
  gtk_main();
  return st.exit_code;
}
