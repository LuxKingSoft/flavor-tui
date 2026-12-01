#include "core/flv.h"
#include "../core/canvas_private.h"
#include "event/keys.h"
#include <termios.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/time.h>

/*
 * backend/flv_backend_linux.c - Linux terminal implementation of the flavorcurses engine.
 *
 * This file contains the platform-specific code to interact with the
 * Linux terminal. It manages raw mode, input parsing (keys, mouse, UTF-8),
 * terminal capability detection, and ANSI sequence rendering.
 */

/* --- Terminal Capability Detection --- */

/* Global state for color mode */
static flv_color_depth g_color_depth = FLV_COLOR_DEPTH_256;

static struct termios orig_termios;
static int term_width = 80, term_height = 24;

/* Click detection state */
static int press_x = -1, press_y = -1;
static int is_pressed = 0;
static flv_event queued_ev;
static int queued_event = 0;

/* ------------------------------------------------------------- */
/*  TERMINAL CAPABILITIES: STYLE AND UTF-8 SUPPORT               */
/* ------------------------------------------------------------- */

/*
 * detect_terminal_capabilities - Determines color and styling support.
 *
 * Uses environment variables and standard checks (NO_COLOR, TERM, COLORTERM, isatty)
 * to gracefully degrade colors if the terminal does not support them.
 */
static void detect_terminal_capabilities(void)
{
	/* If output is not a TTY (e.g., piped to a file), disable colors */
	if (!isatty(STDOUT_FILENO))
	{
		g_color_depth = FLV_COLOR_DEPTH_NONE;
		return;
	}

	/* Respect the NO_COLOR standard (https://no-color.org/) */
	const char *no_color = getenv("NO_COLOR");
	if (no_color && *no_color != '\0')
	{
		g_color_depth = FLV_COLOR_DEPTH_NONE;
		return;
	}

	/* Check if the terminal is "dumb" (no escape sequences) */
	const char *term = getenv("TERM");
	if (term && strcmp(term, "dumb") == 0)
	{
		g_color_depth = FLV_COLOR_DEPTH_NONE;
		return;
	}

	/* Check for TrueColor (24-bit RGB) support */
	const char *colorterm = getenv("COLORTERM");
	if (colorterm && (strstr(colorterm, "truecolor") || strstr(colorterm, "24bit")))
	{
		g_color_depth = FLV_COLOR_DEPTH_TRUECOLOR;
		return;
	}

	/* Check for 256-color support (standard for most modern terminals) */
	if (term && strstr(term, "256color"))
	{
		g_color_depth = FLV_COLOR_DEPTH_256;
		return;
	}
	/* Fallback to 16-color
	 * At this point it is assumed that TERM is set.
	 * if TERM is set and not "dumb", it supports at least 8 or 16 colors.
	 * This covers xterm, screen, linux, vt100, etc.
	 * if TERM is not set at all (unusual); it is assumed to support 16 colors.
	 */
	g_color_depth = FLV_COLOR_DEPTH_16;
}

flv_color_depth flv_get_color_depth(void)
{
	return g_color_depth;
}

bool flv_supports_color(void)
{
	return g_color_depth != FLV_COLOR_DEPTH_NONE;
}

bool flv_supports_truecolor(void)
{
	return g_color_depth == FLV_COLOR_DEPTH_TRUECOLOR;
}

/*
 * flv_supports_utf8 - Check if the terminal environment supports UTF-8.
 *
 * Examines the locale environment variables (LC_ALL, LC_CTYPE, LANG)
 * for UTF-8 indicators. It uses a manual case-insensitive search to
 * avoid depending on non-standard extensions like strcasestr().
 */
bool flv_supports_utf8(void)
{
	const char *lang = getenv("LC_ALL");
	if (!lang || !*lang) lang = getenv("LC_CTYPE");
	if (!lang || !*lang) lang = getenv("LANG");

	if (!lang) return false;

	/*
	 * Check for common case variations of UTF-8.
	 * The vast majority of systems use "UTF-8" or "utf8".
	 */
	if (strstr(lang, "UTF-8") || strstr(lang, "utf8") ||
		strstr(lang, "UTF8") || strstr(lang, "utf-8"))
	{
		return true;
	}

	return false;
}

/*
 * cfmakeraw_local - Configure a termios struct into raw mode.
 *
 * Manually implemented to avoid depending on the non-standard cfmakeraw()
 * extension from the C library.
 */
static void cfmakeraw_local(struct termios *t)
{
	t->c_iflag &= ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
	t->c_oflag &= ~OPOST;
	t->c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
	t->c_cflag &= ~(CSIZE | PARENB);
	t->c_cflag |= CS8;
}

/*
 * flv_init - Initialize the terminal.
 *
 * Detects capabilities, puts the terminal in raw mode, enters the
 * alternative screen buffer, hides the cursor, and enables mouse tracking.
 */
bool flv_init(void)
{
	detect_terminal_capabilities();

	tcgetattr(STDIN_FILENO, &orig_termios);
	struct termios raw = orig_termios;
	cfmakeraw_local(&raw);
	tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);

	/* Enter alternative buffer, hide cursor, enable SGR mouse */
	write(STDOUT_FILENO, "\e[?1049h\e[?25l\e[?1000h\e[?1006h", 26);

	struct winsize w;
	if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &w) == 0)
	{
		term_width = w.ws_col;
		term_height = w.ws_row;
	}
	return true;
}

/*
 * flv_get_size - Retrieve the current terminal dimensions.
 */
void flv_get_size(int *width, int *height)
{
	*width = term_width;
	*height = term_height;
}

/*
 * append_color - Generate the appropriate ANSI sequence for colors.
 *
 * Logic:
 *   - If colors are disabled, do nothing.
 *   - If 16-color mode is active, it uses the legacy ANSI sequences
 *     (30-37 / 90-97 for fg, 40-47 / 100-107 for bg). This is necessary
 *     for strict terminals like the Linux console that do not support
 *     the extended 38;5;n syntax.
 *   - If TrueColor is supported and the color value is > 255, it is
 *     interpreted as a 24-bit RGB hex value (e.g., 0xFF5500).
 *   - Otherwise, it uses the standard 256-color palette format.
 */
static void append_color(char **ptr, int fg, int bg)
{
	if (g_color_depth == FLV_COLOR_DEPTH_NONE)
	{
		return;
	}

	*ptr += sprintf(*ptr, "\e[");

	/*
	 * 16-color mode: use legacy ANSI sequences.
	 * 256-color and TrueColor terminals also support these, but we
	 * only use them when explicitly limited to 16 colors.
	 */
	if (g_color_depth == FLV_COLOR_DEPTH_16)
	{
		if (fg != -1)
		{
			int c = fg % 16;
			if (c < 8)
			{
				*ptr += sprintf(*ptr, "%d", 30 + c);
			}
			else
			{
				*ptr += sprintf(*ptr, "%d", 90 + (c - 8));
			}
		}
		else
		{
			*ptr += sprintf(*ptr, "39");
		}

		if (bg != -1)
		{
			*ptr += sprintf(*ptr, ";");
			int c = bg % 16;
			if (c < 8)
			{
				*ptr += sprintf(*ptr, "%d", 40 + c);
			}
			else
			{
				*ptr += sprintf(*ptr, "%d", 100 + (c - 8));
			}
		}
		else
		{
			*ptr += sprintf(*ptr, ";49");
		}

		*ptr += sprintf(*ptr, "m");
		return;
	}

	/*
	 * TrueColor and 256-color mode.
	 */
	if (fg != -1)
	{
		if (g_color_depth == FLV_COLOR_DEPTH_TRUECOLOR && fg > 255)
		{
			*ptr += sprintf(*ptr, "38;2;%d;%d;%d", (fg >> 16) & 0xFF, (fg >> 8) & 0xFF, fg & 0xFF);
		}
		else
		{
			*ptr += sprintf(*ptr, "38;5;%d", fg % 256);
		}
	}
	else
	{
		*ptr += sprintf(*ptr, "39");
	}

	if (bg != -1)
	{
		*ptr += sprintf(*ptr, ";");
		if (g_color_depth == FLV_COLOR_DEPTH_TRUECOLOR && bg > 255)
		{
			*ptr += sprintf(*ptr, "48;2;%d;%d;%d", (bg >> 16) & 0xFF, (bg >> 8) & 0xFF, bg & 0xFF);
		}
		else
		{
			*ptr += sprintf(*ptr, "48;5;%d", bg % 256);
		}
	}
	else
	{
		*ptr += sprintf(*ptr, ";49");
	}

	*ptr += sprintf(*ptr, "m");
}

/*
 * flv_render - Draw the canvas to the physical screen.
 *
 * Iterates over the canvas buffer, generating ANSI escape sequences
 * for colors, attributes, and text content.
 */
void flv_render(flv_canvas *c)
{
	if (!c) return;

	/* Allocate enough for ANSI sequences and UTF-8 */
	char *out = malloc(c->width * c->height * 64 + 1024);
	if (!out) return;

	char *ptr = out;

	for (int y = 0; y < c->height; y++)
	{
		ptr += sprintf(ptr, "\e[%d;1H", y + 1);

		for (int x = 0; x < c->width; x++)
		{
			flv_cell *cell = &c->cells[y * c->width + x];
			unsigned int cp = cell->ch ? cell->ch : ' ';
			int fg = cell->style.fg;
			int bg = cell->style.bg;

			/* Append adaptive color sequence */
			append_color(&ptr, fg, bg);

			/* Append attributes */
			if (cell->style.attrs & FLV_ATTR_BOLD) ptr += sprintf(ptr, "\e[1m");
			if (cell->style.attrs & FLV_ATTR_DIM) ptr += sprintf(ptr, "\e[2m");
			if (cell->style.attrs & FLV_ATTR_UNDERLINE) ptr += sprintf(ptr, "\e[4m");
			if (cell->style.attrs & FLV_ATTR_REVERSE) ptr += sprintf(ptr, "\e[7m");

			/* Encode UTF-8 */
			if (cp < 0x80) *ptr++ = cp;
			else if (cp < 0x800) { *ptr++ = 0xC0 | (cp >> 6); *ptr++ = 0x80 | (cp & 0x3F); }
			else if (cp < 0x10000) { *ptr++ = 0xE0 | (cp >> 12); *ptr++ = 0x80 | ((cp >> 6) & 0x3F); *ptr++ = 0x80 | (cp & 0x3F); }
			else { *ptr++ = 0xF0 | (cp >> 18); *ptr++ = 0x80 | ((cp >> 12) & 0x3F); *ptr++ = 0x80 | ((cp >> 6) & 0x3F); *ptr++ = 0x80 | (cp & 0x3F); }

			/* Reset attributes at the end of each cell */
			ptr += sprintf(ptr, "\e[0m");
		}
	}

	write(STDOUT_FILENO, out, ptr - out);
	free(out);
}

/*
 * flv_wait_event - Process input events from the terminal.
 *
 * Handles keyboard, mouse, and UTF-8 multibyte characters.
 * Uses a 50ms timeout to distinguish between a standalone ESC key
 * and ALT+key combinations.
 *
 * This function is blocking. If you need a non-blocking function,
 * you should use flv_wait_event_timeout.
 */
void flv_wait_event(flv_event *ev)
{
	if (queued_event)
	{
		*ev = queued_ev;
		queued_event = 0;
		return;
	}

	unsigned char buf[64];
	int n = read(STDIN_FILENO, buf, sizeof(buf));
	if (n <= 0) { ev->type = FLV_EV_NONE; return; }

	ev->type = FLV_EV_KEY;
	ev->key = 0;

	if (buf[0] == 0x1B) /* ESC or ALT or Function Key */
	{
		if (n == 1)
		{
			fd_set fds;
			struct timeval tv;
			tv.tv_sec = 0;
			tv.tv_usec = 50000; /* 50ms timeout */

			FD_ZERO(&fds);
			FD_SET(STDIN_FILENO, &fds);

			int ret = select(STDIN_FILENO + 1, &fds, NULL, NULL, &tv);
			if (ret > 0)
			{
				int m = read(STDIN_FILENO, buf + 1, sizeof(buf) - 1);
				if (m > 0) n += m;
			}
			else
			{
				ev->key = FLV_KEY_ESC;
				return;
			}
		}

		if (n >= 3 && buf[1] == '[')
		{
			if (buf[2] == 'A') ev->key = FLV_KEY_UP;
			else if (buf[2] == 'B') ev->key = FLV_KEY_DOWN;
			else if (buf[2] == 'C') ev->key = FLV_KEY_RIGHT;
			else if (buf[2] == 'D') ev->key = FLV_KEY_LEFT;
			else if (buf[2] == 'H') ev->key = FLV_KEY_HOME;
			else if (buf[2] == 'F') ev->key = FLV_KEY_END;
			else if (buf[2] == 'Z') ev->key = FLV_KEY_SHIFT_TAB;
			else if (n >= 4 && buf[2] == '5' && buf[3] == '~') ev->key = FLV_KEY_PAGE_UP;
			else if (n >= 4 && buf[2] == '6' && buf[3] == '~') ev->key = FLV_KEY_PAGE_DOWN;
			else if (n >= 4 && buf[2] == '2' && buf[3] == '~') ev->key = FLV_KEY_INSERT;
			else if (n >= 4 && buf[2] == '3' && buf[3] == '~') ev->key = FLV_KEY_DELETE;
			else if (buf[2] == '<')
			{
				ev->type = FLV_EV_MOUSE;
				int b, x, y;
				char type_char;
				if (sscanf((char*)buf + 3, "%d;%d;%d%c", &b, &x, &y, &type_char) == 4)
				{
					ev->mouse_x = x - 1;
					ev->mouse_y = y - 1;
					if (type_char == 'M')
					{
						if (b & 32) { ev->mouse_ev = FLV_MOUSE_EVENT_MOVE; }
						else
						{
							ev->mouse_ev = FLV_MOUSE_EVENT_PRESS;
							press_x = ev->mouse_x;
							press_y = ev->mouse_y;
							is_pressed = 1;
						}
					}
					else if (type_char == 'm')
					{
						ev->mouse_ev = FLV_MOUSE_EVENT_RELEASE;
						if (is_pressed && ev->mouse_x == press_x && ev->mouse_y == press_y)
						{
							queued_ev = *ev;
							queued_ev.mouse_ev = FLV_MOUSE_EVENT_CLICK;
							queued_event = 1;
						}
						is_pressed = 0;
					}
				}
			}
		}
		else if (n >= 3 && buf[1] == 'O')
		{
			if (buf[2] == 'P') ev->key = FLV_KEY_F(1);
			else if (buf[2] == 'Q') ev->key = FLV_KEY_F(2);
			else if (buf[2] == 'R') ev->key = FLV_KEY_F(3);
			else if (buf[2] == 'S') ev->key = FLV_KEY_F(4);
		}
		else if (n >= 2)
		{
			ev->key = FLV_KEY_ALT(buf[1]);
		}
		else
		{
			ev->key = FLV_KEY_ESC;
		}
	}
	else if (buf[0] >= 0x80) /* UTF-8 multibyte */
	{
		int len = 0;
		if ((buf[0] & 0xE0) == 0xC0) len = 2;
		else if ((buf[0] & 0xF0) == 0xE0) len = 3;
		else if ((buf[0] & 0xF8) == 0xF0) len = 4;
		else { ev->key = 0xFFFD; return; }

		if (n < len)
		{
			int m = read(STDIN_FILENO, buf + n, len - n);
			n += m;
		}

		if (n >= len)
		{
			unsigned cp = 0;
			if (len == 2) cp = ((buf[0] & 0x1F) << 6) | (buf[1] & 0x3F);
			else if (len == 3) cp = ((buf[0] & 0x0F) << 12) | ((buf[1] & 0x3F) << 6) | (buf[2] & 0x3F);
			else if (len == 4) cp = ((buf[0] & 0x07) << 18) | ((buf[1] & 0x3F) << 12) | ((buf[2] & 0x3F) << 6) | (buf[3] & 0x3F);
			ev->key = cp;
		}
	}
	else
	{
		ev->key = buf[0];
	}
}

/*
 * flv_wait_event_timeout - Waits the specified time (in milliseconds)
 * for an input event and processes it upon receipt; otherwise, returns control.
 *
 * Handles keyboard, mouse, and UTF-8 multibyte characters.
 * Uses a 50ms timeout to distinguish between a standalone ESC key
 * and ALT+key combinations.
 *
 * This is a non-blocking function.
 */
bool flv_wait_event_timeout(flv_event *ev, int timeout_ms)
{
	if (!ev) return false;

	if (queued_event)
	{
		*ev = queued_ev;
		queued_event = 0;
		return true;
	}

	fd_set fds;
	struct timeval tv;
	tv.tv_sec  = timeout_ms / 1000;
	tv.tv_usec = (timeout_ms % 1000) * 1000;

	FD_ZERO(&fds);
	FD_SET(STDIN_FILENO, &fds);

	int r = select(STDIN_FILENO + 1, &fds, NULL, NULL, &tv);
	if (r <= 0)
	{
		ev->type = FLV_EV_NONE;
		return false;
	}

	flv_wait_event(ev);   /* read is ready, won't block */
	return true;
}

/*
 * flv_shutdown - Restore the terminal to its original state.
 */
void flv_shutdown(void)
{
	write(STDOUT_FILENO, "\e[?25h\e[?1006l\e[?1000l\e[?1049l", 29);
	tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios);
}
