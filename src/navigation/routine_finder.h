#ifndef BLITE_ROUTINE_FINDER_H
#define BLITE_ROUTINE_FINDER_H

#include "documents/document.h"
#include "foundation/pointer_list.h"
#include "highlighting/syntax_highlighter.h"
#include "routine.h"

/*
 * Finds the routines of a document with its language's "routine" patterns,
 * or with general patterns for languages that have none. Lines inside block
 * comments and multi-line strings (as the coloring sees them) and lines that
 * start with a comment are skipped.
 */
typedef struct RoutineFinder RoutineFinder;

/* Declarations introduced by a keyword: def, function, func, fn, sub, proc, class ... */
extern const char *const routine_keyword_pattern;
/* C-style declarations: type words, a name and "(", not ending with ";". */
extern const char *const routine_c_style_pattern;
/* C++ member functions defined outside their class without a return type. */
extern const char *const routine_qualified_pattern;

RoutineFinder *routine_finder_new(SyntaxHighlighter *highlighter);
void routine_finder_free(RoutineFinder *finder);
/* Adds the routines (Routine*, caller frees with routine_free) in line order. */
void routine_finder_find(RoutineFinder *finder, Document *document, PointerList *routines);

#endif
