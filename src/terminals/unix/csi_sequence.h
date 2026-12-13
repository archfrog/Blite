#ifndef BLITE_CSI_SEQUENCE_H
#define BLITE_CSI_SEQUENCE_H

/* A control sequence "ESC [ parameters final" as read from the terminal. */
typedef struct CsiSequence
{
    unsigned char parameters[40];
    int parameter_count;
    unsigned char final_byte;
    int is_complete;
} CsiSequence;

/* The index-th ';'-separated number (sub-parameters after ':' ignored); `fallback` if missing or 0. */
int csi_sequence_number(const CsiSequence *sequence, int index, int fallback);

#endif
