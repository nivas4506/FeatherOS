/*
 * feather-monitor - FeatherOS Resource & AI Telemetry Monitor (GTK3/Wayland)
 *
 * Live 2-second monitor for CPU, RAM, LZ4 zRAM compression, and featherd AI.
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
  GtkWidget *cpu_bar;
  GtkWidget *cpu_lbl;
  GtkWidget *ram_bar;
  GtkWidget *ram_lbl;
  GtkWidget *zram_lbl;
  GtkWidget *ai_lbl;
  unsigned long long prev_total;
  unsigned long long prev_idle;
} MonitorState;

static char *read_cmd(const char *cmd) {
  FILE *fp = popen(cmd, "r");
  if (!fp)
    return g_strdup("(unavailable)");
  GString *s = g_string_new("");
  char buf[256];
  while (fgets(buf, sizeof(buf), fp))
    g_string_append(s, buf);
  pclose(fp);
  return g_string_free(s, FALSE);
}

static gboolean update_metrics(gpointer data) {
  MonitorState *st = (MonitorState *)data;

  /* 1. CPU usage from /proc/stat */
  FILE *fstat = fopen("/proc/stat", "r");
  if (fstat) {
    unsigned long long u = 0, n = 0, s = 0, id = 0, io = 0, irq = 0, sirq = 0;
    if (fscanf(fstat, "cpu %llu %llu %llu %llu %llu %llu %llu", &u, &n, &s,
               &id, &io, &irq, &sirq) >= 4) {
      unsigned long long idle = id + io;
      unsigned long long total = u + n + s + idle + irq + sirq;
      if (st->prev_total > 0 && total > st->prev_total) {
        double dt = (double)(total - st->prev_total);
        double did = (double)(idle - st->prev_idle);
        double pct = (dt - did) / dt;
        if (pct < 0.0)
          pct = 0.0;
        if (pct > 1.0)
          pct = 1.0;
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(st->cpu_bar), pct);
        char cbuf[64];
        snprintf(cbuf, sizeof(cbuf), "CPU Load: %.1f%%", pct * 100.0);
        gtk_label_set_text(GTK_LABEL(st->cpu_lbl), cbuf);
      }
      st->prev_total = total;
      st->prev_idle = idle;
    }
    fclose(fstat);
  }

  /* 2. Memory usage from /proc/meminfo */
  FILE *fmem = fopen("/proc/meminfo", "r");
  if (fmem) {
    unsigned long total_kb = 0, avail_kb = 0;
    char key[64];
    unsigned long val = 0;
    while (fscanf(fmem, "%63s %lu kB\n", key, &val) == 2) {
      if (strcmp(key, "MemTotal:") == 0)
        total_kb = val;
      else if (strcmp(key, "MemAvailable:") == 0)
        avail_kb = val;
    }
    fclose(fmem);
    if (total_kb > 0) {
      unsigned long used_kb =
          (total_kb > avail_kb) ? (total_kb - avail_kb) : 0;
      double frac = (double)used_kb / (double)total_kb;
      gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(st->ram_bar), frac);
      char rbuf[128];
      snprintf(rbuf, sizeof(rbuf), "Memory: %lu MB / %lu MB (%.1f%%)",
               used_kb / 1024, total_kb / 1024, frac * 100.0);
      gtk_label_set_text(GTK_LABEL(st->ram_lbl), rbuf);
    }
  }

  /* 3. zRAM stats */
  FILE *fz = fopen("/sys/block/zram0/mm_stat", "r");
  if (fz) {
    unsigned long long orig = 0, compr = 0, mem_used = 0;
    if (fscanf(fz, "%llu %llu %llu", &orig, &compr, &mem_used) == 3) {
      char zbuf[160];
      double ratio = (compr > 0) ? (double)orig / (double)compr : 1.0;
      snprintf(zbuf, sizeof(zbuf),
               "LZ4 zRAM: %.1f MB uncompressed -> %.1f MB in RAM (%.2fx ratio)",
               (double)orig / (1024.0 * 1024.0),
               (double)compr / (1024.0 * 1024.0), ratio);
      gtk_label_set_text(GTK_LABEL(st->zram_lbl), zbuf);
    }
    fclose(fz);
  } else {
    gtk_label_set_text(GTK_LABEL(st->zram_lbl), "LZ4 zRAM: inactive");
  }

  /* 4. featherd AI status */
  char *ai = read_cmd("/usr/bin/feather-ai status 2>&1");
  gtk_label_set_text(GTK_LABEL(st->ai_lbl), ai);
  g_free(ai);

  return G_SOURCE_CONTINUE;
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

  MonitorState *st = g_new0(MonitorState, 1);

  GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(win), "AI & Resource Monitor");
  gtk_window_set_default_size(GTK_WINDOW(win), 560, 440);
  gtk_window_set_position(GTK_WINDOW(win), GTK_WIN_POS_CENTER);
  g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
  g_signal_connect(win, "key-press-event", G_CALLBACK(on_key_press), NULL);

  GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_container_set_border_width(GTK_CONTAINER(root), 18);
  gtk_container_add(GTK_CONTAINER(win), root);

  gtk_box_pack_start(
      GTK_BOX(root),
      feather_ui_header("utilities-system-monitor", "AI & Resource Monitor",
                        "Live CPU, RAM, LZ4 zRAM, and featherd telemetry"),
      FALSE, FALSE, 0);

  GtkWidget *res_card = feather_ui_card(8);
  gtk_box_pack_start(GTK_BOX(root), res_card, FALSE, FALSE, 0);

  st->cpu_lbl = gtk_label_new("CPU Load: sampling...");
  gtk_widget_set_halign(st->cpu_lbl, GTK_ALIGN_START);
  gtk_box_pack_start(GTK_BOX(res_card), st->cpu_lbl, FALSE, FALSE, 0);
  st->cpu_bar = gtk_progress_bar_new();
  gtk_box_pack_start(GTK_BOX(res_card), st->cpu_bar, FALSE, FALSE, 0);

  st->ram_lbl = gtk_label_new("Memory: sampling...");
  gtk_widget_set_halign(st->ram_lbl, GTK_ALIGN_START);
  gtk_box_pack_start(GTK_BOX(res_card), st->ram_lbl, FALSE, FALSE, 0);
  st->ram_bar = gtk_progress_bar_new();
  gtk_box_pack_start(GTK_BOX(res_card), st->ram_bar, FALSE, FALSE, 0);

  st->zram_lbl = gtk_label_new("LZ4 zRAM: checking...");
  gtk_widget_set_halign(st->zram_lbl, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(st->zram_lbl),
                              "mono");
  gtk_box_pack_start(GTK_BOX(res_card), st->zram_lbl, FALSE, FALSE, 2);

  GtkWidget *ai_card = feather_ui_card(6);
  gtk_box_pack_start(GTK_BOX(root), ai_card, TRUE, TRUE, 0);

  GtkWidget *ai_hdr = gtk_label_new("Feather AI Core (featherd)");
  gtk_widget_set_halign(ai_hdr, GTK_ALIGN_START);
  gtk_style_context_add_class(gtk_widget_get_style_context(ai_hdr),
                              "sec-title");
  gtk_box_pack_start(GTK_BOX(ai_card), ai_hdr, FALSE, FALSE, 0);

  st->ai_lbl = gtk_label_new("");
  gtk_widget_set_halign(st->ai_lbl, GTK_ALIGN_START);
  gtk_widget_set_valign(st->ai_lbl, GTK_ALIGN_START);
  gtk_label_set_selectable(GTK_LABEL(st->ai_lbl), TRUE);
  gtk_style_context_add_class(gtk_widget_get_style_context(st->ai_lbl), "mono");
  gtk_box_pack_start(GTK_BOX(ai_card), st->ai_lbl, TRUE, TRUE, 0);

  update_metrics(st);
  g_timeout_add_seconds(2, update_metrics, st);

  gtk_widget_show_all(win);
  gtk_main();
  return 0;
}
