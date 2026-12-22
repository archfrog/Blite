#ifndef BLITE_DOCUMENT_SEARCHER_H
#define BLITE_DOCUMENT_SEARCHER_H

#include <stdbool.h>

#include "compiled_pattern.h"
#include "documents/document.h"
#include "joined_text.h"
#include "search_bounds.h"
#include "search_match.h"

/*
 * Searches documents forward or backward with a compiled pattern, within
 * optional bounds. The joined text of the last document searched is cached
 * until the document changes.
 */
typedef struct DocumentSearcher DocumentSearcher;

DocumentSearcher *document_searcher_new(void);
void document_searcher_free(DocumentSearcher *self);
/* True if the last search gave up (a pathological pattern). */
bool document_searcher_timed_out(const DocumentSearcher *self);
/* The joined text of a document (owned by the searcher; valid until the next call). */
JoinedText *document_searcher_text_of(DocumentSearcher *self, Document *document);
/* The first match from `from`; NULL if none. Free the result with search_match_free. */
SearchMatch *document_searcher_find(DocumentSearcher *self, Document *document, const CompiledPattern *pattern,
                                    TextPosition from, bool backward, const SearchBounds *bounds);

#endif
