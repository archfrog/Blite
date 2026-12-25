#include "tab_stops.h"

void tab_stops_init_width(TabStops *self, int width)
{
    self->stops[0] = width;
    self->count = 1;
    self->distance = width;
}

TabStopsProblem tab_stops_set_columns(TabStops *self, const int *columns, int count)
{
    if (count <= 0)
        return TAB_STOPS_NONE;
    if (count > TAB_STOPS_MAX)
        return TAB_STOPS_TOO_MANY;
    for (int i = 0; i < count; i++)
    {
        if (columns[i] < 2 || columns[i] > TAB_STOPS_MAX_COLUMN)
            return TAB_STOPS_OUT_OF_RANGE;
        if (i > 0 && columns[i] <= columns[i - 1])
            return TAB_STOPS_NOT_INCREASING;
    }
    int distance = count == 1 ? columns[0] - 1 : columns[count - 1] - columns[count - 2];
    if (distance > TAB_STOPS_MAX_WIDTH)
        return TAB_STOPS_TOO_FAR_APART;
    TabStops stops;
    stops.count = count;
    stops.distance = distance;
    for (int i = 0; i < count; i++)
        stops.stops[i] = columns[i] - 1;
    if (tab_stops_is_even(&stops))
        tab_stops_init_width(&stops, distance);
    *self = stops;
    return TAB_STOPS_VALID;
}

bool tab_stops_is_even(const TabStops *self)
{
    for (int i = 0; i < self->count; i++)
    {
        if (self->stops[i] != (i + 1) * self->distance)
            return false;
    }
    return true;
}

int tab_stops_width(const TabStops *self)
{
    return self->distance;
}

int tab_stops_next(const TabStops *self, int column)
{
    int last = self->stops[self->count - 1];
    if (column < last)
    {
        for (int i = 0; i < self->count; i++)
        {
            if (self->stops[i] > column)
                return self->stops[i];
        }
    }
    return last + ((column - last) / self->distance + 1) * self->distance;
}

int tab_stops_previous(const TabStops *self, int column)
{
    int last = self->stops[self->count - 1];
    if (column > last)
        return last + (column - last - 1) / self->distance * self->distance;
    int previous = 0;
    for (int i = 0; i < self->count && self->stops[i] < column; i++)
        previous = self->stops[i];
    return previous;
}

void tab_stops_describe(const TabStops *self, StringBuilder *text)
{
    if (tab_stops_is_even(self))
    {
        int width = self->distance;
        sb_append_format(text, "%d, %d, %d ... (tab width %d)", width + 1, 2 * width + 1, 3 * width + 1, width);
        return;
    }
    for (int i = 0; i < self->count; i++)
        sb_append_format(text, "%d, ", self->stops[i] + 1);
    int last = self->stops[self->count - 1];
    sb_append_format(text, "%d, %d ... (then every %d)", last + self->distance + 1, last + 2 * self->distance + 1, self->distance);
}

void tab_stops_write(const TabStops *self, StringBuilder *text)
{
    for (int i = 0; i < self->count; i++)
        sb_append_format(text, i == 0 ? "%d" : " %d", self->stops[i] + 1);
}

bool tab_stops_equal(const TabStops *a, const TabStops *b)
{
    if (a->count != b->count || a->distance != b->distance)
        return false;
    for (int i = 0; i < a->count; i++)
    {
        if (a->stops[i] != b->stops[i])
            return false;
    }
    return true;
}
