// SPDX-License-Identifier: GPL-3.0-or-later
//
// The small part of the curses terminal library that GlkTerm uses, for the
// text screen and keyboard of the M9.
//
// Curses is the usual way for a Unix program to draw on a text terminal.
// GlkTerm is written against it. Providing this subset lets GlkTerm run on
// the M9 without changes to its drawing code.
//
// The curses names are short and common (move, clear, refresh...). To keep
// them from clashing with other code they are macros here; the real
// functions are named m9_curses_*.

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// A character with its looks: the character in the low bits, A_* flags above.
typedef unsigned long chtype;

// GlkTerm only ever passes the screen itself to the functions that take a
// window, so a window carries no information here.
typedef struct m9_curses_window WINDOW;
extern WINDOW *stdscr;
extern WINDOW *curscr;

// Size of the screen in text rows and columns.
extern int LINES;
extern int COLS;

#ifndef TRUE
#define TRUE    1
#endif
#ifndef FALSE
#define FALSE   0
#endif

#define OK      0
#define ERR     (-1)

// Looks, to be combined with a character or passed to attrset()/attron().
#define A_NORMAL        0x00000UL
#define A_CHARTEXT      0x0FFFFUL
#define A_REVERSE       0x10000UL
#define A_BOLD          0x20000UL
#define A_UNDERLINE     0x40000UL
#define A_DIM           0x80000UL
// Not part of curses: marks what the player typed, which the M9 screen
// shows in its own colour.
#define A_INPUT         0x100000UL

// Values getch() returns for keys that are not characters.
#define KEY_DOWN        0x102
#define KEY_UP          0x103
#define KEY_LEFT        0x104
#define KEY_RIGHT       0x105
#define KEY_HOME        0x106
#define KEY_BACKSPACE   0x107
#define KEY_DC          0x14A
#define KEY_IC          0x14B
#define KEY_NPAGE       0x152
#define KEY_PPAGE       0x153
#define KEY_ENTER       0x157
#define KEY_END         0x168
#define KEY_HELP        0x16B
// Not part of curses: keys of the M9 with which the player moves between
// screens. getch() only returns them after m9_input_report_screen_keys(true);
// see m9_input.h.
#define KEY_M9_MENU     0x1F0   // the key with the speech balloon with lines
#define KEY_M9_BACK     0x1F1   // the key with the bent arrow
#define KEY_M9_HOME     0x1F2   // the key with the house

// Starting and stopping. The settings functions exist for programs that
// call them; this screen has only one way of working.
#define initscr()               m9_curses_initscr()
#define endwin()                m9_curses_endwin()
#define cbreak()                OK
#define noecho()                OK
#define nonl()                  OK
#define intrflush(window, on)   OK
#define keypad(window, on)      OK
#define scrollok(window, on)    OK

// Drawing. Nothing appears on the display before refresh().
// curs_set(0) hides the cursor, curs_set(1) shows it.
#define move(y, x)              m9_curses_move((y), (x))
#define addch(ch)               m9_curses_addch(ch)
#define mvaddch(y, x, ch)       (m9_curses_move((y), (x)), m9_curses_addch(ch))
#define addstr(text)            m9_curses_addstr(text)
#define clrtoeol()              m9_curses_clrtoeol()
#define clear()                 m9_curses_clear()
#define attrset(looks)          m9_curses_attrset(looks)
#define attron(looks)           m9_curses_attron(looks)
#define attroff(looks)          m9_curses_attroff(looks)
#define curs_set(visibility)    m9_curses_curs_set(visibility)
#define refresh()               m9_curses_refresh()
#define wrefresh(window)        m9_curses_redraw()

// Input. getch() waits for a key; how long is set by halfdelay() (tenths of
// a second) or timeout() (milliseconds; negative waits without limit).
// When the time runs out getch() returns ERR.
#define getch()                 m9_curses_getch()
#define halfdelay(tenths)       m9_curses_timeout((tenths) * 100)
#define timeout(milliseconds)   m9_curses_timeout(milliseconds)

WINDOW *m9_curses_initscr(void);
int m9_curses_endwin(void);
int m9_curses_move(int y, int x);
int m9_curses_addch(chtype ch);
int m9_curses_addstr(const char *text);
int m9_curses_clrtoeol(void);
int m9_curses_clear(void);
int m9_curses_attrset(chtype looks);
int m9_curses_attron(chtype looks);
int m9_curses_attroff(chtype looks);
int m9_curses_curs_set(int visibility);
int m9_curses_refresh(void);
int m9_curses_redraw(void);
int m9_curses_getch(void);
int m9_curses_timeout(int milliseconds);

#ifdef __cplusplus
}
#endif
