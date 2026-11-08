#include "core/flv.h"
#include "../core/canvas_private.h"
#include "event/keys.h"
#include <termios.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/time.h>

static struct termios orig_termios;
static int term_width = 80, term_height = 24;

/* Click detection state */
static int press_x = -1, press_y = -1;
static int is_pressed = 0;
static flv_event queued_ev;
static int queued_event = 0;

static void cfmakeraw_local(struct termios *t)
{
	t->c_iflag &= ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
	t->c_oflag &= ~OPOST;
	t->c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
	t->c_cflag &= ~(CSIZE | PARENB);
	t->c_cflag |= CS8;
}

bool flv_init(void)
{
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

void flv_get_size(int *width, int *height)
{
	*width = term_width;
	*height = term_height;
}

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
	if (n <= 0) return;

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

void flv_render(flv_canvas *c)
{
	if (!c) return;

	/* Allocate enough for ANSI sequences and UTF-8 */
	char *out = malloc(c->width * c->height * 32 + 1024);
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

			if (fg == -1 && bg == -1) ptr += sprintf(ptr, "\e[39;49m");
			else if (fg == -1) ptr += sprintf(ptr, "\e[39;48;5;%dm", bg);
			else if (bg == -1) ptr += sprintf(ptr, "\e[38;5;%d;49m", fg);
			else ptr += sprintf(ptr, "\e[38;5;%d;48;5;%dm", fg, bg);

			if (cell->style.attrs & FLV_ATTR_BOLD) ptr += sprintf(ptr, "\e[1m");
			if (cell->style.attrs & FLV_ATTR_DIM) ptr += sprintf(ptr, "\e[2m");
			if (cell->style.attrs & FLV_ATTR_UNDERLINE) ptr += sprintf(ptr, "\e[4m");
			if (cell->style.attrs & FLV_ATTR_REVERSE) ptr += sprintf(ptr, "\e[7m");

			/* UTF-8 encode */
			if (cp < 0x80) *ptr++ = cp;
			else if (cp < 0x800) { *ptr++ = 0xC0 | (cp >> 6); *ptr++ = 0x80 | (cp & 0x3F); }
			else if (cp < 0x10000) { *ptr++ = 0xE0 | (cp >> 12); *ptr++ = 0x80 | ((cp >> 6) & 0x3F); *ptr++ = 0x80 | (cp & 0x3F); }
			else { *ptr++ = 0xF0 | (cp >> 18); *ptr++ = 0x80 | ((cp >> 12) & 0x3F); *ptr++ = 0x80 | ((cp >> 6) & 0x3F); *ptr++ = 0x80 | (cp & 0x3F); }

			ptr += sprintf(ptr, "\e[0m");
		}
	}

	write(STDOUT_FILENO, out, ptr - out);
	free(out);
}

void flv_shutdown(void)
{
	write(STDOUT_FILENO, "\e[?25h\e[?1006l\e[?1000l\e[?1049l", 29);
	tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios);
}
