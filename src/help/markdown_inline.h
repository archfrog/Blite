#ifndef BLITE_MARKDOWN_INLINE_H
#define BLITE_MARKDOWN_INLINE_H

#include "styled_text.h"

/*
 * Reads the inline part of GitHub's Markdown, in the subset the manual uses, and adds it to `out`: `code`, **strong** (also
 * __strong__), *emphasis* (also _emphasis_), [links](target), ![images](file) as their alternative text, <https://...>, backslash
 * escapes and the entities &amp; &lt; &gt; &quot; &nbsp; &ndash; &mdash;. Runs of white space become one space, and the text
 * starts and ends without one. Anything else, such as HTML tags, is kept as it is.
 */
void markdown_inline_parse(const char *text, StyledText *out);

#endif
