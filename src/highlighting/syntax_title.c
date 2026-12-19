#include "syntax_title.h"

#include <string.h>

#include "foundation/memory.h"

typedef struct KnownTitle
{
    const char *syntax_name;
    const char *title;
} KnownTitle;

/* The names that are not just the syntax name with a capital first letter. */
static const KnownTitle known_titles[] = {
    { "asm", "Assembly" },
    { "awk", "AWK" },
    { "changelog", "ChangeLog" },
    { "cmake", "CMake" },
    { "csharp", "C#" },
    { "css", "CSS" },
    { "html", "HTML" },
    { "javascript", "JavaScript" },
    { "json", "JSON" },
    { "m", "Objective-C" },
    { "man", "Man page" },
    { "nanohelp", "nano help" },
    { "nanorc", "nanorc" },
    { "nftables", "nftables" },
    { "ocaml", "OCaml" },
    { "php", "PHP" },
    { "po", "PO" },
    { "pov", "POV-Ray" },
    { "powershell", "PowerShell" },
    { "sh", "Shell" },
    { "sources.list", "sources.list" },
    { "spec", "RPM spec" },
    { "sql", "SQL" },
    { "tex", "TeX" },
    { "xml", "XML" },
    { "yaml", "YAML" },
};

char *syntax_title(const char *syntax_name)
{
    for (size_t i = 0; i < sizeof known_titles / sizeof known_titles[0]; i++)
    {
        if (strcmp(syntax_name, known_titles[i].syntax_name) == 0)
        {
            return mem_strdup(known_titles[i].title);
        }
    }
    char *title = mem_strdup(syntax_name);
    if (title[0] >= 'a' && title[0] <= 'z')
    {
        title[0] = (char)(title[0] - 'a' + 'A');
    }
    return title;
}
