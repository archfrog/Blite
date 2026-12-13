#ifndef BLITE_CLOCK_H
#define BLITE_CLOCK_H

/* A monotonic clock in milliseconds (for timeouts). */
long long clock_milliseconds(void);

/* Sleeps for a while. */
void clock_sleep(int milliseconds);

#endif
