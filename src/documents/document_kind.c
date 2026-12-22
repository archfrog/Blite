#include "document_kind.h"

#include <string.h>

#include "highlighting/syntax_definition.h"

/* True if `text` ends with `suffix`, ignoring ASCII case. */
static bool ends_with_ignoring_case(const char *text, const char *suffix)
{
    size_t text_length = strlen(text);
    size_t suffix_length = strlen(suffix);
    if (suffix_length > text_length)
    {
        return false;
    }
    const char *tail = text + text_length - suffix_length;
    for (size_t i = 0; i < suffix_length; i++)
    {
        char a = tail[i];
        char b = suffix[i];
        if (a >= 'A' && a <= 'Z')
        {
            a = (char)(a - 'A' + 'a');
        }
        if (a != b)
        {
            return false;
        }
    }
    return true;
}

typedef struct FileKind
{
    const char *const *syntaxes;   /* names of syntaxes, NULL after the last one */
    const char *const *extensions; /* also NULL after the last one */
} FileKind;

static bool is_of_kind(Document *document, const FileKind *kind)
{
    const SyntaxDefinition *syntax = document_highlight(document)->syntax;
    for (int i = 0; syntax != NULL && kind->syntaxes[i] != NULL; i++)
    {
        if (strcmp(syntax->name, kind->syntaxes[i]) == 0)
        {
            return true;
        }
    }
    for (int i = 0; kind->extensions[i] != NULL; i++)
    {
        if (ends_with_ignoring_case(document_file_name(document), kind->extensions[i]))
        {
            return true;
        }
    }
    return false;
}

bool document_kind_is_markdown(Document *document)
{
    static const char *const syntaxes[] = { "markdown", "Markdown", NULL };
    static const char *const extensions[] = { ".md", ".mkd", ".mkdn", ".mdown", ".mdx", ".markdown", NULL };
    static const FileKind markdown = { syntaxes, extensions };
    return is_of_kind(document, &markdown);
}

bool document_kind_is_patch(Document *document)
{
    static const char *const syntaxes[] = { "patch", NULL };
    static const char *const extensions[] = { ".diff", ".patch", ".debdiff", ".rej", NULL };
    static const FileKind patch = { syntaxes, extensions };
    return is_of_kind(document, &patch);
}
