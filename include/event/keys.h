#ifndef FLAVOR_EVENT_KEYS_H
#define FLAVOR_EVENT_KEYS_H

/*
 * event/keys.h - Standard key codes for the toolkit.
 *
 * The backend translates native OS/terminal events into these values.
 */

/* --- ASCII Control Characters (0x00 - 0x1F, 0x7F) --- */
#define FLV_KEY_NULL        0x00
#define FLV_KEY_CTRL_A      0x01
#define FLV_KEY_CTRL_B      0x02
#define FLV_KEY_CTRL_C      0x03
#define FLV_KEY_CTRL_D      0x04
#define FLV_KEY_CTRL_E      0x05
#define FLV_KEY_CTRL_F      0x06
#define FLV_KEY_CTRL_G      0x07
#define FLV_KEY_CTRL_H      0x08 /* Traditional Backspace */
#define FLV_KEY_TAB         0x09
#define FLV_KEY_CTRL_I      0x09
#define FLV_KEY_LINEFEED    0x0A /* \n (Ctrl+J) */
#define FLV_KEY_CTRL_J      0x0A
#define FLV_KEY_CTRL_K      0x0B
#define FLV_KEY_CTRL_L      0x0C
#define FLV_KEY_ENTER       0x0D /* \r (Carriage Return) */
#define FLV_KEY_CTRL_M      0x0D
#define FLV_KEY_CTRL_N      0x0E
#define FLV_KEY_CTRL_O      0x0F
#define FLV_KEY_CTRL_P      0x10
#define FLV_KEY_CTRL_Q      0x11
#define FLV_KEY_CTRL_R      0x12
#define FLV_KEY_CTRL_S      0x13
#define FLV_KEY_CTRL_T      0x14
#define FLV_KEY_CTRL_U      0x15
#define FLV_KEY_CTRL_V      0x16
#define FLV_KEY_CTRL_W      0x17
#define FLV_KEY_CTRL_X      0x18
#define FLV_KEY_CTRL_Y      0x19
#define FLV_KEY_CTRL_Z      0x1A
#define FLV_KEY_ESC         0x1B
#define FLV_KEY_ESCAPE      0x1B

/* --- Standard Printable ASCII --- */
#define FLV_KEY_SPACE       0x20
#define FLV_KEY_DELETE      0x7F /* Modern Terminal Backspace (0177) */

/* --- Navigation & Extended Keys --- */
/* We use the 0x1000 range to avoid clashing with ASCII */
#define FLV_KEY_UP          0x1001
#define FLV_KEY_DOWN        0x1002
#define FLV_KEY_LEFT        0x1003
#define FLV_KEY_RIGHT       0x1004
#define FLV_KEY_HOME        0x1005
#define FLV_KEY_END         0x1006
#define FLV_KEY_PAGE_UP     0x1007
#define FLV_KEY_PAGE_DOWN   0x1008
#define FLV_KEY_INSERT      0x1009
#define FLV_KEY_SHIFT_TAB   0x100A /* Shift+Tab (Backtab) */

/* --- Modifier Helpers (Optional use) --- */

/* --- Function Keys (F1 - F12) --- */
#define FLV_KEY_F(n)        (0x2000 + (n))

#define FLV_KEY_CTRL(c)     ((c) & 0x1F)       /* Ctrl+Letter (e.g., Ctrl+A is 0x01) */
#define FLV_KEY_ALT(c)      (0x4000 + (c))     /* Pseudo-code for Alt+Letter */

#endif /* FLAVOR_EVENT_KEYS_H */
