#include "csi_sequence.h"

int csi_sequence_number(const CsiSequence *sequence, int index, int fallback)
{
    int field = 0;
    int value = 0;
    int in_sub_parameter = 0;
    for (int i = 0; i <= sequence->parameter_count; i++)
    {
        if (i == sequence->parameter_count || sequence->parameters[i] == ';')
        {
            if (field == index)
            {
                return value != 0 ? value : fallback;
            }
            field++;
            value = 0;
            in_sub_parameter = 0;
            continue;
        }
        unsigned char c = sequence->parameters[i];
        if (c == ':')
        {
            in_sub_parameter = 1;
        }
        else if (!in_sub_parameter && c >= '0' && c <= '9')
        {
            value = value * 10 + (c - '0');
        }
        else if (!in_sub_parameter)
        {
            value = 0; /* not a number (int.TryParse fails) */
            in_sub_parameter = 1;
        }
    }
    return fallback;
}
