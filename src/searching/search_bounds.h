#ifndef BLITE_SEARCH_BOUNDS_H
#define BLITE_SEARCH_BOUNDS_H

/* A range of joined-text offsets that matches must lie in (a marked block). */
typedef struct SearchBounds
{
    int start;
    int end;
} SearchBounds;

#endif
