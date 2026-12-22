#ifndef BLITE_DOCUMENT_KIND_H
#define BLITE_DOCUMENT_KIND_H

#include <stdbool.h>

#include "document.h"

/*
 * What kind of text a document holds, for commands that treat some kinds differently. It is found by the syntax and by the
 * extension, as the syntax can be off or chosen by the user.
 */
bool document_kind_is_markdown(Document *document);
/* The output of diff. */
bool document_kind_is_patch(Document *document);

#endif
