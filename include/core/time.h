#ifndef FLAVOR_CORE_TIME_H
#define FLAVOR_CORE_TIME_H

#include <stdint.h>
#include <time.h>

/*
 * flv_now_ms - Monotonic time in milliseconds.
 *
 * CLOCK_MONOTONIC is immune to wall-clock changes (NTP, DST, user
 * setting the clock). Critical for the click-flash deadline: if the
 * wall clock jumped backward during a 150 ms flash, the flash would
 * never expire; if it jumped forward, it would expire prematurely.
 *
 * Not portable to Windows (clock_gettime is POSIX). When the
 * Windows backend lands, provide a QueryPerformanceCounter-based
 * implementation in flv_backend_win32.c and keep this one for POSIX.
 */
static inline uint64_t flv_now_ms(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

#endif /* FLAVOR_CORE_TIME_H */
