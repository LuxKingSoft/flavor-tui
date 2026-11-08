#ifndef FLAVOR_CANVAS_PRIVATE_H
#define FLAVOR_CANVAS_PRIVATE_H

#include "../../include/core/canvas.h"

/*
 * flv_cell - Represents a single character and its style on the screen.
 * This is an implementation detail, only visible to the canvas and the backend.
 */
typedef struct {
	unsigned int ch;
	flv_style style;
} flv_cell;

/*
 * struct flv_canvas - The memory representation of the screen.
 * This layout is hidden from widgets, but exposed to the backend
 * so it can iterate efficiently to render the screen.
 */
struct flv_canvas {
	flv_rect rect;
	int width;
	int height;
	flv_cell *cells;
};

#endif /* FLAVOR_CANVAS_PRIVATE_H */
