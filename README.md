# flavor

A modern TUI toolkit for C, built from scratch — no ncurses, no PDCurses,
no external dependencies beyond libc and POSIX.

`flavor` provides a **widget model** (window, form, layout, list, button,
textbox, text, scrollbar), an **in-memory canvas** with proper clipping,
**UTF-8** throughout, **truecolor** support with graceful degradation to
256/16 colors, **SGR mouse** input, and a **CSS-inspired theming system**
(`normal`, `hover`, `focus`, `active`, `disabled`) that maps 1:1 to the
CSS pseudo-classes web developers already know.

The backend is a small, self-contained file that uses `termios` + ANSI
escape sequences directly. It auto-detects the terminal's color depth
(truecolor / 256 / 16 / none), UTF-8 support, and `NO_COLOR`, so the same
code works identically in a modern terminal emulator, a Linux console,
or over SSH.

## Features

- **Widget model with vtable dispatch** — every widget starts with a
  `flv_widget` base (single inheritance in C) and custom widgets plug in
  through a small, stable interface.
- **Layouts and forms** — vertical/horizontal layouts, focusable forms
  with scrolling, focus cycling, tab stops and `on_focus_change`.
- **Rich text input** — single-line and multi-line, word/line wrap,
  horizontal/vertical scrollbars, UTF-8 aware cursor, interceptor hook
  for IMEs and auto-correction.
- **Theming** — every widget carries a 5-state `flv_widget_theme`. Override
  any state (colors, borders, attributes) per widget or globally.
- **Form validation** — HTML5-style rules on textboxes (`required`,
  `minlength`/`maxlength`, `pattern`, `type=email|url|number|password`,
  `min`/`max`/`step`, custom validator) and form-level aggregation
  (`novalidate`, `check_validity`, `report_validity`).
- **UTF-8 everywhere** — codepoint-aware drawing, cursor movement,
  truncation and case mapping.
- **Single-file backend** — no ncurses state machine to fight. Read and
  write ANSI directly, keep the frame budget predictable.
- **Small and dependency-free** — only libc + POSIX. Builds with CMake.

## Quick example

... (paste the form example)

## Status

Early-stage. The API is not yet frozen; expect breaking changes between
0.x releases. The Linux backend is functional and used by the bundled
examples. A Windows backend and additional widgets are planned.
