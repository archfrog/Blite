#include "recovered_text.h"

#include <stdlib.h>
#include <time.h>

#include "foundation/memory.h"

RecoveredText *recovered_text_new(char *recovery_path, char *file_path, long long saved, char *data, size_t length)
{
    RecoveredText *self = mem_zalloc(sizeof(RecoveredText));
    self->recovery_path = recovery_path;
    self->file_path = file_path;
    self->saved = saved;
    self->data = data;
    self->length = length;
    return self;
}

void recovered_text_free(RecoveredText *self)
{
    if (self == NULL)
    {
        return;
    }
    free(self->recovery_path);
    free(self->file_path);
    free(self->data);
    free(self);
}

void recovered_text_time(const RecoveredText *self, char *buffer, size_t size)
{
    time_t when = (time_t)self->saved;
    struct tm *local = localtime(&when);
    if (size == 0)
    {
        return;
    }
    if (local == NULL || strftime(buffer, size, "%Y-%m-%d %H:%M", local) == 0)
    {
        buffer[0] = '\0';
    }
}
