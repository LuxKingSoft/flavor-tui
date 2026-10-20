#include "core/error.h"

const char *err_message(flavor_error code)
{
	switch (code) {
		case FLV_OK:            return "no error";
		case FLV_END:           return "end of stream";
		case FLV_INVALID_ARG:   return "invalid argument";
		case FLV_NO_MEMORY:     return "out of memory";
		case FLV_PERMISSION:    return "permission denied";
		case FLV_NOT_FOUND:     return "not found";
		case FLV_NOT_DIR:       return "not a directory";
		case FLV_NAME_TOO_LONG: return "name too long";
		case FLV_TOO_MANY_OPEN: return "too many open files";
		case FLV_LOOP:          return "too many symbolic links";
		case FLV_IO:            return "I/O error";
		case FLV_THREAD:        return "thread error";
		case FLV_CANCELLED:     return "operation cancelled";
		case FLV_BUSY:          return "resource busy";
		case FLV_WOULD_BLOCK:   return "would block";
		default:                return "unknown error";
	}
}
