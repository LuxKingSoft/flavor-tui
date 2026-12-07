#include "core/flv.h"
#include "widget/window.h"
#include "widget/form.h"
#include "widget/text.h"
#include "widget/button.h"
#include "event/keys.h"

#include <locale.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* ================================================================== */
/*  Callbacks                                                          */
/* ================================================================== */

/*
 * on_link_click - Demo of the on_click event (mouse and Enter).
 *
 * Receives the clicked flv_text and a status flv_text where the result
 * is written, so the user sees the reaction on the same screen.
 */
static void on_link_click(flv_widget *self, void *user)
{
	flv_text *t      = (flv_text *)self;
	flv_text *status = (flv_text *)user;
	char buf[160];
	snprintf(buf, sizeof(buf), "✓ Clicked: \"%s\"", flv_text_get_text(t));
	flv_text_set_text(status, buf);
}

/* Counter for the dynamic append demo. */
static int g_append_count = 0;

/* ================================================================== */
/*  Main                                                               */
/* ================================================================== */

int main(void)
{
	setlocale(LC_ALL, "");
	flv_init();

	int w, h;
	flv_get_size(&w, &h);
	flv_canvas *canvas = flv_canvas_new(w, h);

	/* --- Window ------------------------------------------------- */
	flv_window *win = flv_window_new();
	win->base.rect = flv_rect_make(2, 1, w - 4, h - 2);
	flv_window_set_border(win, flv_border_double(), flv_style_default(),
						  "flv_text demo — [Tab] focus · [F1] append · [F2] color · [ESC] exit");
	flv_window_set_hide_top_line(win, 1);
	flv_window_set_screen_rect(win, flv_rect_make(0, 0, w, h));

	/* --- Form (colored to test transparency) ------------------- */
	flv_form *form = flv_form_new();
	form->base.rect = flv_window_content_rect(win);
	flv_form_config(form, 0, 0);
	flv_form_set_wrap_focus(form, 1);   /* Tab cycles inside the form */

	/*
	 * Blue background (fg=15 white, bg=4 blue). Every text with
	 * TRANSPARENT bg (the default) will show this blue.
	 */
	form->base.theme.normal.bg = flv_style_make(15, 4, 0);

	/* ============================================================ */
	/*  Header (center + BOLD + transparent)                       */
	/* ============================================================ */
	flv_text *header = flv_text_new("flv_text widget feature tour");
	header->base.rect.h = 1;
	header->align = FLV_TEXT_ALIGN_CENTER;
	header->base.theme.normal.bg =
	flv_style_make(11, FLV_COLOR_TRANSPARENT, FLV_ATTR_BOLD);
	flv_form_add(form, (flv_widget *)header);

	/* ============================================================ */
	/*  Alignment                                                  */
	/* ============================================================ */
	flv_text *s1 = flv_text_new("[1] Alignment");
	s1->base.rect.h = 1;
	s1->base.theme.normal.bg =
	flv_style_make(11, FLV_COLOR_TRANSPARENT, FLV_ATTR_BOLD);
	flv_form_add(form, (flv_widget *)s1);

	flv_text *a_left = flv_text_new("LEFT");
	a_left->base.rect.h = 1;
	a_left->align = FLV_TEXT_ALIGN_LEFT;
	a_left->base.theme.normal.bg.attrs |= FLV_ATTR_UNDERLINE;
	flv_form_add(form, (flv_widget *)a_left);

	flv_text *a_center = flv_text_new("CENTER");
	a_center->base.rect.h = 1;
	a_center->align = FLV_TEXT_ALIGN_CENTER;
	a_center->base.theme.normal.bg.attrs |= FLV_ATTR_UNDERLINE;
	flv_form_add(form, (flv_widget *)a_center);

	flv_text *a_right = flv_text_new("RIGHT");
	a_right->base.rect.h = 1;
	a_right->align = FLV_TEXT_ALIGN_RIGHT;
	a_right->base.theme.normal.bg.attrs |= FLV_ATTR_UNDERLINE;
	flv_form_add(form, (flv_widget *)a_right);

	/* ============================================================ */
	/*  Multi-line (\n)                                            */
	/* ============================================================ */
	flv_text *s2 = flv_text_new("[2] Multi-line with \\n");
	s2->base.rect.h = 1;
	s2->base.theme.normal.bg =
	flv_style_make(11, FLV_COLOR_TRANSPARENT, FLV_ATTR_BOLD);
	flv_form_add(form, (flv_widget *)s2);

	flv_text *multi = flv_text_new("Line one\nLine two\nLine three");
	multi->base.rect.h = 3;
	flv_form_add(form, (flv_widget *)multi);

	/* ============================================================ */
	/*  Transparency (form's bg shows through)                     */
	/* ============================================================ */
	flv_text *s3 = flv_text_new("[3] Transparency — form's blue shows through");
	s3->base.rect.h = 1;
	s3->base.theme.normal.bg =
	flv_style_make(11, FLV_COLOR_TRANSPARENT, FLV_ATTR_BOLD);
	flv_form_add(form, (flv_widget *)s3);

	/* No theme touch: TRANSPARENT by default */
	flv_text *transp = flv_text_new(
		"This text uses the default TRANSPARENT bg — no box, just glyphs.");
	transp->base.rect.h = 1;
	flv_form_add(form, (flv_widget *)transp);

	/* ============================================================ */
	/*  Solid bg -> inline box (HTML <span> semantics)             */
	/* ============================================================ */
	flv_text *s4 = flv_text_new("[4] Solid bg paints inline box only");
	s4->base.rect.h = 1;
	s4->base.theme.normal.bg =
	flv_style_make(11, FLV_COLOR_TRANSPARENT, FLV_ATTR_BOLD);
	flv_form_add(form, (flv_widget *)s4);

	/* Solid bg: only the inline box is painted, not the whole rect */
	flv_text *solid = flv_text_new("Black on green, up to the last glyph");
	solid->base.rect.h = 1;
	solid->base.theme.normal.bg = flv_style_make(0, 10, 0);
	flv_form_add(form, (flv_widget *)solid);

	/* ============================================================ */
	/*  Ellipsis (right clip with "...")                           */
	/* ============================================================ */
	flv_text *s5 = flv_text_new("[5] Ellipsis on clipping");
	s5->base.rect.h = 1;
	s5->base.theme.normal.bg =
	flv_style_make(11, FLV_COLOR_TRANSPARENT, FLV_ATTR_BOLD);
	flv_form_add(form, (flv_widget *)s5);

	/* Long enough to be truncated in any reasonable terminal */
	flv_text *ellip = flv_text_new(
		"The quick brown fox jumps over the lazy dog. "
		"The quick brown fox jumps over the lazy dog. "
		"The quick brown fox jumps over the lazy dog. "
		"The quick brown fox jumps over the lazy dog.");
	ellip->base.rect.h = 1;
	flv_form_add(form, (flv_widget *)ellip);

	flv_text *no_ellip = flv_text_new(
		"Same length but ellipsis disabled — clipped silently at the edge "
		"(and the rest of the sentence is thrown away with no marker)");
	no_ellip->base.rect.h = 1;
	flv_text_set_ellipsis(no_ellip, 0);
	flv_form_add(form, (flv_widget *)no_ellip);

	/* ============================================================ */
	/*  Focus + hover + click                                      */
	/* ============================================================ */
	flv_text *s6 = flv_text_new("[6] Focusable + clickable (Tab, hover, click, Enter)");
	s6->base.rect.h = 1;
	s6->base.theme.normal.bg =
	flv_style_make(11, FLV_COLOR_TRANSPARENT, FLV_ATTR_BOLD);
	flv_form_add(form, (flv_widget *)s6);

	flv_text *link = flv_text_new("→ Click me (or focus with Tab and press Enter)");
	link->base.rect.h = 1;
	link->base.theme.normal.bg  = flv_style_make(6,  FLV_COLOR_TRANSPARENT, 0);
	link->base.theme.hover.bg   = flv_style_make(0,  6, FLV_ATTR_BOLD);          /* negro sobre cyan */
	link->base.theme.focus.bg = flv_style_make(0, 11, FLV_ATTR_BOLD | FLV_ATTR_UNDERLINE); /* negro sobre amarillo */
	link->base.on_click      = on_link_click;
	link->base.on_click_user = NULL;   /* se asigna abajo, tras crear status */
	flv_text_set_focusable(link, 1);
	flv_form_add(form, (flv_widget *)link);

	flv_text *status = flv_text_new("(no click yet)");
	status->base.rect.h = 1;
	status->base.theme.normal.bg = flv_style_make(3, FLV_COLOR_TRANSPARENT, 0);
	flv_form_add(form, (flv_widget *)status);

	/* Bind now that status exists. */
	link->base.on_click_user = status;

	/* ============================================================ */
	/*  Theme color override (F2 toggles)                          */
	/* ============================================================ */
	flv_text *s7 = flv_text_new("[7] Theme override — F2 toggles red/green");
	s7->base.rect.h = 1;
	s7->base.theme.normal.bg =
	flv_style_make(11, FLV_COLOR_TRANSPARENT, FLV_ATTR_BOLD);
	flv_form_add(form, (flv_widget *)s7);

	/* Static red: like setting `color: red` in CSS on this element. */
	flv_text *red_line = flv_text_new("✗ static red — theme.normal.bg.fg = 1");
	red_line->base.rect.h = 1;
	red_line->base.theme.normal.bg =
	flv_style_make(1, FLV_COLOR_TRANSPARENT, 0);   /* fg = red */
	flv_form_add(form, (flv_widget *)red_line);

	/* Static yellow: same pattern, different color. */
	flv_text *yellow_line = flv_text_new("⚠ static yellow — theme.normal.bg.fg = 3");
	yellow_line->base.rect.h = 1;
	yellow_line->base.theme.normal.bg =
	flv_style_make(3, FLV_COLOR_TRANSPARENT, 0);   /* fg = yellow */
	flv_form_add(form, (flv_widget *)yellow_line);

	/* Toggle target: F2 flips between red and green by writing to
	 * theme.normal.bg.fg. This is the runtime equivalent of what a
	 * `classList.toggle('error')` would do in the browser. */
	flv_text *color_demo = flv_text_new("→ Press F2 to toggle my color");
	color_demo->base.rect.h = 1;
	color_demo->base.theme.normal.bg =
	flv_style_make(2, FLV_COLOR_TRANSPARENT, 0);   /* starts green */
	flv_form_add(form, (flv_widget *)color_demo);

	/* ============================================================ */
	/*  Dynamic (set_text / append_text at runtime)                */
	/* ============================================================ */
	flv_text *s8 = flv_text_new("[8] Dynamic — F1 appends, F2 toggles color");
	s8->base.rect.h = 1;
	s8->base.theme.normal.bg =
	flv_style_make(11, FLV_COLOR_TRANSPARENT, FLV_ATTR_BOLD);
	flv_form_add(form, (flv_widget *)s8);

	flv_text *dyn = flv_text_new("Initial content");
	dyn->base.rect.h = 4;   /* room for initial + up to 3 appends */
	flv_form_add(form, (flv_widget *)dyn);

	/* Button so Tab has a second focusable target. */
	flv_button *btn = flv_button_new("A real button (Tab again)", NULL, NULL);
	flv_form_add(form, (flv_widget *)btn);

	/* ============================================================ */
	/*  Setup                                                       */
	/* ============================================================ */
	flv_window_add_child(win, (flv_widget *)form);
	flv_widget_set_focused((flv_widget *)win, 1);

	/* ============================================================ */
	/*  Main loop                                                   */
	/* ============================================================ */
	int running = 1;
	while (running)
	{
		flv_canvas_fill(canvas, flv_canvas_rect(canvas), ' ',
						flv_style_default());
		flv_widget_draw((flv_widget *)win, canvas);
		flv_render(canvas);

		flv_event ev;
		flv_wait_event(&ev);

		if (ev.type == FLV_EV_KEY)
		{
			int ch = ev.key;
			if (ch == FLV_KEY_ESC) { running = 0; continue; }

			if (ch == FLV_KEY_F(1))
			{
				char buf[64];
				snprintf(buf, sizeof(buf), "\nAppended #%d", ++g_append_count);
				flv_text_append_text(dyn, buf);
				continue;
			}

			if (ch == FLV_KEY_F(2))
			{
				static int toggle = 0;
				toggle = !toggle;
				/* Toggle the fg color directly on the theme. This is the
				 * replacement for the removed flv_widget_set_validity():
				 * the app owns the state, the widget just paints it. */
				color_demo->base.theme.normal.bg.fg = toggle ? 1 : 2;   /* red : green */
				continue;
			}

			flv_widget_handle_key((flv_widget *)win, ch);
		}
		else if (ev.type == FLV_EV_MOUSE)
		{
			flv_widget_handle_mouse((flv_widget *)win, ev.mouse_ev,
									ev.mouse_x, ev.mouse_y);
		}

		/*
		 * Clear expired flashes so themed flashes fade properly.
		 * Without this call, any widget that started a flash via
		 * flv_widget_emit_click() stays in theme.active forever,
		 * which overrides theme.focus and makes the focused state
		 * invisible for that widget.
		 */
		flv_widget_tick((flv_widget *)win);
	}

	/* ============================================================ */
	/*  Cleanup (the form does not own its children)               */
	/* ============================================================ */
	flv_widget_destroy((flv_widget *)win);
	flv_widget_destroy((flv_widget *)form);

	flv_widget_destroy((flv_widget *)btn);
	flv_widget_destroy((flv_widget *)dyn);
	flv_widget_destroy((flv_widget *)s8);
	flv_widget_destroy((flv_widget *)color_demo);
	flv_widget_destroy((flv_widget *)yellow_line);
	flv_widget_destroy((flv_widget *)red_line);
	flv_widget_destroy((flv_widget *)s7);
	flv_widget_destroy((flv_widget *)link);
	flv_widget_destroy((flv_widget *)status);
	flv_widget_destroy((flv_widget *)s6);
	flv_widget_destroy((flv_widget *)no_ellip);
	flv_widget_destroy((flv_widget *)ellip);
	flv_widget_destroy((flv_widget *)s5);
	flv_widget_destroy((flv_widget *)solid);
	flv_widget_destroy((flv_widget *)s4);
	flv_widget_destroy((flv_widget *)transp);
	flv_widget_destroy((flv_widget *)s3);
	flv_widget_destroy((flv_widget *)multi);
	flv_widget_destroy((flv_widget *)s2);
	flv_widget_destroy((flv_widget *)a_right);
	flv_widget_destroy((flv_widget *)a_center);
	flv_widget_destroy((flv_widget *)a_left);
	flv_widget_destroy((flv_widget *)s1);
	flv_widget_destroy((flv_widget *)header);

	flv_canvas_free(canvas);
	flv_shutdown();
	return 0;
}
