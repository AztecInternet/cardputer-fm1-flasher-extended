// Screen and keys: the log (to /fm1/log.txt and the advanced mode's console)
// and the guided mode's instrument-styled pages.
#pragma once
#include <HWCDC.h>
#include <M5Cardputer.h>

#include "ui_keys.h"
#include "contextual_ui.h"

extern HWCDC dbg_serial;

// Not a global reference: M5Cardputer lives in another file and may not be
// constructed yet when this file's globals are initialized.
#define lcd (M5Cardputer.Display)

// One line in /fm1/log.txt and the console's buffer (drawn only while the
// console is on screen).
void ulog(const char *fmt, ...);

namespace ui {

// colours of the guided pages
static constexpr uint16_t CYAN = 0x065F, GREEN = 0x2F2D, ORANGE = 0xFCE3, RED = 0xF9C6, YELLOW = 0xFEA1, GREY = 0x7BEF;

// --- keys
void init_keyboard();
bool g0_pressed();
// '\n' ENTER or G0, 27 ESC (` or DEL), a ui_key navigation value, a
// lower-case printable character, or 0. On the installed M5Cardputer library,
// the physical arrows are Fn+; (up), Fn+, (left), Fn+. (down), Fn+/ (right).
int read_key();
// Opt in only on navigation screens. Up/Down can repeat; actions cannot.
int read_navigation_key();
void wait_released();
bool any_key_cancel();

// --- Phase 1 primary navigation
// Returns 0..3: Install Firmware, Rescue, Advanced, Settings.
int home_menu(int initial_sel = 0);
// Returns 0 for SD Card, 1 for Firmware Hub, or -1 to return Home.
int firmware_source_menu(int initial_sel = 0);
void settings_screen();

// --- the advanced mode's console: a title, the last log lines, a status line
void console(const char *title, uint16_t color);
void status(const char *fmt, ...);
void clear_log();
void hide_console();  // keep logging active without drawing the console
void show_console();  // the log as it is, for "details" from the guided mode
bool copy_log_text(char *output, size_t output_size);

// --- guided pages: measured body text, semantic status and contextual actions.
// Legacy key/hint/right data remains accepted while guided.cpp derives the
// visible action labels from each page's existing accepted-key set.
void page(const char *art, uint16_t accent, const char *title, const char *body, const char *key = nullptr,
          const char *hint = nullptr, const char *right = "esc",
          const contextual_ui::Actions &actions = {});
// A line in colour under the page's words (e.g. "Card found").
void note(uint16_t color, const char *text);
// A bar under the page's words (done of total).
void progress(uint32_t done, uint32_t total);
// Three dots that move: call it often while waiting.
void spinner();

}  // namespace ui
