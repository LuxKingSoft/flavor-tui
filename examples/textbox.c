/*
 * textbox_example.c - Demonstrates the generic textbox widget.
 *
 * This example showcases the full theming capabilities of the textbox.
 * Each widget uses a completely different color palette for normal,
 * hover, and focused states.
 *
 * It also demonstrates the difference between odd and even height
 * when the FLV_TEXTBOX_VERTICAL_CENTER flag is used, and how to use
 * the on_content_change event to update a dynamic label.
 */

#include "widget/window.h"
#include "widget/form.h"
#include "widget/textbox.h"
#include "widget/button.h"
#include "backend/backend_ncurses.h"

#include <ncurses.h>
#include <locale.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/*
 * widget_label_ctx - Context linking a textbox to its label.
 */
typedef struct {
	flv_button *lbl;
	char prefix[64];
} widget_label_ctx;

/* Global storage for cleanup */
#define NUM_WIDGETS 8
static widget_label_ctx *g_contexts[NUM_WIDGETS];
static flv_button *g_labels[NUM_WIDGETS];
static int g_num_contexts = 0;

/*
 * on_content_changed - Callback fired whenever the textbox text changes.
 *
 * Updates the text of the associated label widget above the input.
 */
static void on_content_changed(flv_widget *self, void *user)
{
	widget_label_ctx *ctx = (widget_label_ctx *)user;
	flv_textbox *tb = (flv_textbox *)self;
	char clean_text[128] = {0};
	const char *text = flv_textbox_get_text(tb);

	/* Sanitize text: replace newlines with spaces so it fits on one line */
	int j = 0;
	for (int i = 0; text[i] && j < 100; i++)
	{
		if (text[i] == '\n' || text[i] == '\r')
			clean_text[j++] = ' ';
		else
			clean_text[j++] = text[i];
	}

	char title[256];
	snprintf(title, sizeof(title), "%s: %s", ctx->prefix, clean_text);

	/* Update the button's label */
	free(ctx->lbl->label);
	ctx->lbl->label = strdup(title);
}

/*
 * add_labeled_input - Helper to create a label and link it to a textbox.
 *
 * Styles the label button to look like plain text, creates the context,
 * and adds both widgets to the form.
 */
static void add_labeled_input(flv_form *form, flv_textbox *tb, const char *prefix)
{
	flv_button *lbl = flv_button_new(prefix, NULL, NULL);

	/* Style the button to look like a plain text label */
	lbl->base.theme.normal.border = flv_border_none();
	lbl->base.theme.normal.bg = flv_style_default();
	lbl->base.theme.hover.border = flv_border_none();
	lbl->base.theme.hover.bg = flv_style_default();
	lbl->base.theme.focused.border = flv_border_none();
	lbl->base.theme.focused.bg = flv_style_default();
	lbl->base.rect.h = 1;

	widget_label_ctx *ctx = calloc(1, sizeof(widget_label_ctx));
	ctx->lbl = lbl;
	strncpy(ctx->prefix, prefix, sizeof(ctx->prefix) - 1);

	/* Attach the content change event */
	tb->base.on_content_change = on_content_changed;
	tb->base.on_content_change_user = ctx;

	/* Store for cleanup */
	g_contexts[g_num_contexts] = ctx;
	g_labels[g_num_contexts] = lbl;
	g_num_contexts++;

	flv_form_add(form, (flv_widget *)lbl);
	flv_form_add(form, (flv_widget *)tb);
}

/*
 * on_widget_focus_in - Update window title when a textbox gains focus.
 */
static void on_widget_focus_in(flv_widget *self, void *user)
{
	flv_window *win = (flv_window *)user;
	flv_textbox *tb = (flv_textbox *)self;
	char title[128];
	char clean_text[32] = {0};
	const char *text = flv_textbox_get_text(tb);

	int j = 0;
	for (int i = 0; text[i] && j < 20; i++)
	{
		if (text[i] == '\n' || text[i] == '\r') break;
		clean_text[j++] = text[i];
	}

	snprintf(title, sizeof(title), "Focus: %s", clean_text);
	flv_window_set_border(win, flv_border_double(), flv_style_default(), title);
}

/*
 * on_widget_focus_out - Restore window title when a textbox loses focus.
 */
static void on_widget_focus_out(flv_widget *self, void *user)
{
	(void)self;
	flv_window *win = (flv_window *)user;
	flv_window_set_border(win, flv_border_double(), flv_style_default(),
						  "Themed Textbox Example - [Tab] cycle, [F2] caret, [ESC] exit");
}

int main(void)
{
	setlocale(LC_ALL, "");
	initscr();
	cbreak();
	noecho();
	keypad(stdscr, TRUE);
	curs_set(0);

	flv_backend_init();
	flv_backend_enable_mouse();

	flv_canvas *canvas = flv_backend_canvas_from_window(stdscr, flv_rect_make(0, 0, COLS, LINES));

	flv_window *win = flv_window_new();
	win->base.rect = flv_rect_make(2, 1, COLS - 4, LINES - 2);
	flv_window_set_border(win, flv_border_double(), flv_style_default(),
						  "Themed Textbox Example - [Tab] cycle, [F2] caret, [ESC] exit");

	flv_form *form = flv_form_new();
	flv_form_config(form, 1, 1);
	flv_window_add_child(win, (flv_widget *)form);

	/* ------------------------------------------------------------------ */
	/* Red background, no border normally. Yellow border on hover.         */
	/* ------------------------------------------------------------------ */
	flv_textbox *in1 = flv_textbox_new(30, 3, FLV_TEXTBOX_SINGLE_LINE | FLV_TEXTBOX_VERTICAL_CENTER);
	in1->base.theme.normal.border = flv_border_none();
	in1->base.theme.normal.bg     = flv_style_make(15, 1, 0);
	in1->base.theme.hover.border  = flv_border_single();
	in1->base.theme.hover.border_color = flv_style_make(3, FLV_COLOR_DEFAULT, 0);
	in1->base.theme.hover.bg      = flv_style_make(FLV_COLOR_DEFAULT, 8, 0);
	in1->base.theme.focused.border = flv_border_double();
	in1->base.theme.focused.border_color = flv_style_make(6, FLV_COLOR_DEFAULT, 0);
	in1->base.theme.focused.bg    = flv_style_make(15, 4, 0);
	add_labeled_input(form, in1, "Input 1");

	/* ------------------------------------------------------------------ */
	/* Green background with green border. Magenta hover.                  */
	/* ------------------------------------------------------------------ */
	flv_textbox *in2 = flv_textbox_new(30, 4, FLV_TEXTBOX_SINGLE_LINE | FLV_TEXTBOX_VERTICAL_CENTER);
	in2->base.theme.normal.border = flv_border_heavy();
	in2->base.theme.normal.border_color = flv_style_make(2, FLV_COLOR_DEFAULT, 0);
	in2->base.theme.normal.bg     = flv_style_make(0, 10, 0);
	in2->base.theme.hover.border  = flv_border_double();
	in2->base.theme.hover.border_color = flv_style_make(5, FLV_COLOR_DEFAULT, 0);
	in2->base.theme.hover.bg      = flv_style_make(15, 5, 0);
	in2->base.theme.focused.border = flv_border_single();
	in2->base.theme.focused.border_color = flv_style_make(11, FLV_COLOR_DEFAULT, 0);
	in2->base.theme.focused.bg    = flv_style_make(0, 11, 0);
	add_labeled_input(form, in2, "Input 2");

	/* ------------------------------------------------------------------ */
	/* Standard terminal background, light blue border.                    */
	/* ------------------------------------------------------------------ */
	flv_textbox *in3 = flv_textbox_new(30, 3, FLV_TEXTBOX_SINGLE_LINE);
	in3->base.theme.normal.border = flv_border_single();
	in3->base.theme.normal.border_color = flv_style_make(12, FLV_COLOR_DEFAULT, 0);
	in3->base.theme.normal.bg     = flv_style_default();
	in3->base.theme.hover.border  = flv_border_heavy();
	in3->base.theme.hover.border_color = flv_style_make(4, FLV_COLOR_DEFAULT, 0);
	in3->base.theme.hover.bg      = flv_style_make(FLV_COLOR_DEFAULT, 8, 0);
	in3->base.theme.focused.border = flv_border_double();
	in3->base.theme.focused.border_color = flv_style_make(1, FLV_COLOR_DEFAULT, 0);
	in3->base.theme.focused.bg    = flv_style_default();
	add_labeled_input(form, in3, "Input 3");

	/* ------------------------------------------------------------------ */
	/* Black background, white border. Inverted on focus.                  */
	/* ------------------------------------------------------------------ */
	flv_textbox *in4 = flv_textbox_new(30, 4, FLV_TEXTBOX_SINGLE_LINE);
	in4->base.theme.normal.border = flv_border_single();
	in4->base.theme.normal.border_color = flv_style_make(15, FLV_COLOR_DEFAULT, 0);
	in4->base.theme.normal.bg     = flv_style_make(15, 0, 0);
	in4->base.theme.hover.border  = flv_border_single();
	in4->base.theme.hover.border_color = flv_style_make(8, FLV_COLOR_DEFAULT, 0);
	in4->base.theme.hover.bg      = flv_style_make(15, 8, 0);
	in4->base.theme.focused.border = flv_border_double();
	in4->base.theme.focused.border_color = flv_style_make(0, FLV_COLOR_DEFAULT, 0);
	in4->base.theme.focused.bg    = flv_style_make(0, 15, 0);
	add_labeled_input(form, in4, "Input 4");

	/* ------------------------------------------------------------------ */
	/* Centering with ODD height (5). Magenta background.                  */
	/* ------------------------------------------------------------------ */
	flv_textbox *in5 = flv_textbox_new(30, 5, FLV_TEXTBOX_SINGLE_LINE | FLV_TEXTBOX_VERTICAL_CENTER);
	in5->base.theme.normal.border = flv_border_single();
	in5->base.theme.normal.border_color = flv_style_make(15, FLV_COLOR_DEFAULT, 0);
	in5->base.theme.normal.bg     = flv_style_make(15, 5, 0);
	in5->base.theme.hover.border  = flv_border_double();
	in5->base.theme.hover.border_color = flv_style_make(11, FLV_COLOR_DEFAULT, 0);
	in5->base.theme.hover.bg      = flv_style_make(0, 11, 0);
	in5->base.theme.focused.border = flv_border_single();
	in5->base.theme.focused.border_color = flv_style_make(0, FLV_COLOR_DEFAULT, 0);
	in5->base.theme.focused.bg    = flv_style_make(0, 15, 0);
	add_labeled_input(form, in5, "Input 5");

	/* ------------------------------------------------------------------ */
	/* Centering with EVEN height (6). Magenta background.                 */
	/* ------------------------------------------------------------------ */
	flv_textbox *in6 = flv_textbox_new(30, 6, FLV_TEXTBOX_SINGLE_LINE | FLV_TEXTBOX_VERTICAL_CENTER);
	in6->base.theme.normal.border = flv_border_single();
	in6->base.theme.normal.border_color = flv_style_make(15, FLV_COLOR_DEFAULT, 0);
	in6->base.theme.normal.bg     = flv_style_make(15, 5, 0);
	in6->base.theme.hover.border  = flv_border_double();
	in6->base.theme.hover.border_color = flv_style_make(11, FLV_COLOR_DEFAULT, 0);
	in6->base.theme.hover.bg      = flv_style_make(0, 11, 0);
	in6->base.theme.focused.border = flv_border_single();
	in6->base.theme.focused.border_color = flv_style_make(0, FLV_COLOR_DEFAULT, 0);
	in6->base.theme.focused.bg    = flv_style_make(0, 15, 0);
	add_labeled_input(form, in6, "Input 6");

	/* ------------------------------------------------------------------ */
	/* Multi-line text area with word wrap and vertical scrollbar          */
	/* ------------------------------------------------------------------ */
	flv_textbox *area1 = flv_textbox_new(30, 6, FLV_TEXTBOX_WORD_WRAP | FLV_TEXTBOX_VSCROLL);
	area1->base.theme.normal.border = flv_border_single();
	area1->base.theme.normal.border_color = flv_style_default();
	area1->base.theme.normal.bg     = flv_style_default();
	area1->base.theme.hover.border  = flv_border_single();
	area1->base.theme.hover.border_color = flv_style_make(3, FLV_COLOR_DEFAULT, 0);
	area1->base.theme.hover.bg      = flv_style_make(FLV_COLOR_DEFAULT, 8, 0);
	area1->base.theme.focused.border = flv_border_double();
	area1->base.theme.focused.border_color = flv_style_make(11, FLV_COLOR_DEFAULT, 0);
	area1->base.theme.focused.bg    = flv_style_make(0, 11, 0);
	add_labeled_input(form, area1, "Textarea 1");

	/* ------------------------------------------------------------------ */
	/* Code editor style area with both scrollbars                         */
	/* ------------------------------------------------------------------ */
	flv_textbox *area2 = flv_textbox_new(30, 6, FLV_TEXTBOX_HSCROLL | FLV_TEXTBOX_VSCROLL);
	area2->base.theme.normal.border = flv_border_none();
	area2->base.theme.normal.bg     = flv_style_make(0, 6, 0);
	area2->base.theme.hover.border  = flv_border_single();
	area2->base.theme.hover.border_color = flv_style_make(15, FLV_COLOR_DEFAULT, 0);
	area2->base.theme.hover.bg      = flv_style_make(0, 14, 0);
	area2->base.theme.focused.border = flv_border_double();
	area2->base.theme.focused.border_color = flv_style_make(0, FLV_COLOR_DEFAULT, 0);
	area2->base.theme.focused.bg    = flv_style_make(15, 0, 0);
	add_labeled_input(form, area2, "Textarea 2");

	/* Register focus callbacks for textboxes only */
	flv_widget *widgets[] = {
		(flv_widget *)in1, (flv_widget *)in2, (flv_widget *)in3,
		(flv_widget *)in4, (flv_widget *)in5, (flv_widget *)in6,
		(flv_widget *)area1, (flv_widget *)area2
	};

	for (int i = 0; i < 8; i++)
	{
		widgets[i]->on_focus_in = on_widget_focus_in;
		widgets[i]->on_focus_in_user = win;
		widgets[i]->on_focus_out = on_widget_focus_out;
		widgets[i]->on_focus_out_user = win;
	}

	/* Force layout pass */
	flv_widget_draw((flv_widget *)win, canvas);

	/* Set initial texts (triggers on_content_change automatically) */
	flv_textbox_set_text(in1, "Red bg, Cyan border on focus");
	flv_textbox_set_text(in2, "Green bg, Magenta hover");
	flv_textbox_set_text(in3, "Default bg, Red border on focus");
	flv_textbox_set_text(in4, "Black bg, Inverted on focus");
	flv_textbox_set_text(in5, "ODD height (5), Centered");
	flv_textbox_set_text(in6, "EVEN height (6), Centered");
	flv_textbox_set_text(area1, "This is a multi-line text area. It wraps long text to the next line.");
	flv_textbox_set_text(area2, "int main(void) {\n    printf(\"Hello, World!\");\n    return 0;\n}");

	/* Set initial focus explicitly */
	form->focused_index = 0;
	flv_widget_set_focused((flv_widget *)in1, 1);

	int caret_style = 0;
	int running = 1;
	while (running)
	{
		erase();
		flv_widget_draw((flv_widget *)win, canvas);
		refresh();

		int ch = getch();
		if (ch == 27) { running = 0; continue; }

		if (ch == KEY_F(2))
		{
			caret_style = !caret_style;
			unsigned c = caret_style ? '_' : '|';
			flv_textbox_set_caret(in1, c);
			flv_textbox_set_caret(in2, c);
			flv_textbox_set_caret(in3, c);
			flv_textbox_set_caret(in4, c);
			flv_textbox_set_caret(in5, c);
			flv_textbox_set_caret(in6, c);
			flv_textbox_set_caret(area1, c);
			flv_textbox_set_caret(area2, c);
			continue;
		}

		if (ch == KEY_MOUSE)
		{
			MEVENT ev;
			if (getmouse(&ev) == OK)
			{
				if (ev.bstate & BUTTON1_PRESSED)
					flv_widget_handle_mouse((flv_widget *)win, FLV_MOUSE_EVENT_PRESS, ev.x, ev.y);
				if (ev.bstate & BUTTON1_RELEASED)
					flv_widget_handle_mouse((flv_widget *)win, FLV_MOUSE_EVENT_RELEASE, ev.x, ev.y);
				if (ev.bstate & BUTTON1_CLICKED)
					flv_widget_handle_mouse((flv_widget *)win, FLV_MOUSE_EVENT_CLICK, ev.x, ev.y);
				if (ev.bstate & REPORT_MOUSE_POSITION)
					flv_widget_handle_mouse((flv_widget *)win, FLV_MOUSE_EVENT_MOVE, ev.x, ev.y);
			}
			continue;
		}

		flv_widget_handle_key((flv_widget *)win, ch);
	}

	flv_backend_disable_mouse();

	/* Cleanup */
	flv_widget_destroy((flv_widget *)win);
	flv_widget_destroy((flv_widget *)form);
	flv_widget_destroy((flv_widget *)in1);
	flv_widget_destroy((flv_widget *)in2);
	flv_widget_destroy((flv_widget *)in3);
	flv_widget_destroy((flv_widget *)in4);
	flv_widget_destroy((flv_widget *)in5);
	flv_widget_destroy((flv_widget *)in6);
	flv_widget_destroy((flv_widget *)area1);
	flv_widget_destroy((flv_widget *)area2);

	/* Free the label contexts and labels */
	for (int i = 0; i < g_num_contexts; i++)
	{
		flv_widget_destroy((flv_widget *)g_labels[i]);
		free(g_contexts[i]);
	}

	flv_backend_canvas_free(canvas);
	endwin();
	return 0;
}
