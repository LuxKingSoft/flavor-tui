#ifndef FLAVOR_CORE_VALIDITY_H
#define FLAVOR_CORE_VALIDITY_H

/*
 * core/validity.h - Validation result flags shared by all widgets.
 *
 * Mirrors the WHATWG HTML5 ValidityState interface: a widget that
 * can be validated (textbox today, future date picker / select)
 * produces a flv_validity_result and exposes which constraints
 * failed. Containers that aggregate validation (form) sum the
 * results without needing to know each widget's rule set.
 *
 * This header is deliberately widget-agnostic. It defines WHAT
 * failed, not WHY or HOW. The rules (required, minlength, pattern,
 * etc.) live in each widget's header. The style of the error
 * (border color, message placement) is decided by the application,
 * exactly like CSS :invalid is opt-in in the browser.
 *
 * Flags are grouped in a bitfield to keep sizeof(flv_validity_result)
 * at one machine word. All flags are 0 by default; flv_validity_
 * clear() resets them.
 */
typedef struct {
	unsigned value_missing    : 1;   /* required and empty           */
	unsigned type_mismatch    : 1;   /* wrong format for `type`      */
	unsigned pattern_mismatch : 1;   /* did not match `pattern`      */
	unsigned too_long         : 1;   /* > maxlength                  */
	unsigned too_short        : 1;   /* < minlength                  */
	unsigned range_underflow  : 1;   /* < min (numeric types)        */
	unsigned range_overflow   : 1;   /* > max (numeric types)        */
	unsigned step_mismatch    : 1;   /* not a multiple of step       */
	unsigned bad_input        : 1;   /* cannot parse as a number     */
	unsigned custom_error     : 1;   /* set by the app's validator   */
	unsigned valid            : 1;   /* inverse of OR of the above   */
} flv_validity_result;

static inline void flv_validity_clear(flv_validity_result *v)
{
	/* Zero the whole struct so every flag is 0, then mark valid. */
	*v = (flv_validity_result){0};
	v->valid = 1;
}

static inline int flv_validity_is_valid(const flv_validity_result *v)
{
	return !(v->value_missing || v->type_mismatch || v->pattern_mismatch ||
		v->too_long || v->too_short || v->range_underflow ||
		v->range_overflow || v->step_mismatch || v->bad_input ||
		v->custom_error);
}

#endif /* FLAVOR_CORE_VALIDITY_H */
