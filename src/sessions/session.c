#include "session.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "configuration/key_value_file.h"
#include "configuration/key_value_writer.h"
#include "core/file_names.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "platform/file_system.h"

/* Splits deeper than this are not read: no real layout comes near it, and it keeps a damaged file from exhausting the stack. */
#define MAX_LAYOUT_DEPTH 32
/* The largest line or vertical scroll position read from the file (counted from 1). */
#define MAX_LINE (INT_MAX - 1)
/*
 * The largest column or horizontal scroll position read from the file. Far beyond any real line; it keeps a damaged value
 * from putting the cursor so far into virtual space that typing there would fill in billions of spaces.
 */
#define MAX_COLUMN 1000000
/* Ratios are written with this many decimals. */
#define RATIO_DECIMALS 4
#define RATIO_SCALE 10000

struct Session
{
    char *folder;                  /* the project folder: the one holding the project file */
    char *path;                    /* the project file */
    SessionEntryList buffers;
    char *current_path;
    SessionLayoutNode *layout;     /* NULL: a single window */
    bool is_zoomed;
    SessionBookmark bookmarks[BOOKMARK_COUNT];
};

/* ---- paths ---- */

/* A path from the file ("/" separators; relative to the project folder, or "~/..." or absolute) as a full native path. */
static char *full_path_of(const Session *self, const char *stored_path)
{
    char *native = file_names_from_portable(stored_path);
    char *joined = fs_is_rooted(native) ? mem_strdup(native) : fs_join(self->folder, native);
    char *full = fs_full_path(joined);
    free(joined);
    free(native);
    return full;
}

/*
 * A full path as the file stores it: relative to the project folder, with "/" separators. (Only files inside the project
 * are recorded; anything else would be written as file_names_to_portable gives it, "~/..." or absolute.)
 */
static char *stored_path_of(const Session *self, const char *full_path)
{
    if (!fs_is_inside(self->folder, full_path))
        return file_names_to_portable(full_path);
    char *relative = fs_relative_path(self->folder, full_path);
    for (char *p = relative; *p != '\0'; p++)
    {
        if (*p == fs_separator())
            *p = '/';
    }
    return relative;
}

/*
 * True for the sections the session rewrites; every other section of the file is kept as it was. [file] held the positions of
 * closed files before the release of Blite 2.0; it is no longer read or written, and is listed so that saving removes it.
 */
static bool is_session_section(const char *name)
{
    static const char *const names[] = { "session", "buffer", "file", "bookmark", "split", "window" };
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
    {
        if (strcmp(name, names[i]) == 0)
            return true;
    }
    return false;
}

/* ---- bookmarks ---- */

static void clear_bookmarks(Session *self)
{
    for (int i = 0; i < BOOKMARK_COUNT; i++)
    {
        free(self->bookmarks[i].full_path);
        self->bookmarks[i].full_path = NULL;
        self->bookmarks[i].line = 0;
        self->bookmarks[i].column = 0;
    }
}

/* ---- reading ---- */

/*
 * Reads a position key (written counting from 1, at most `maximum`) as a 0-based value; a missing key means the start.
 * Returns false if the value is invalid.
 */
static bool read_position(const KeyValueSection *section, const char *key, int maximum, int *value)
{
    int number = 1;
    if (key_value_section_get_int(section, key, 1, maximum, &number) == KEY_VALUE_INVALID)
        return false;
    *value = number - 1;
    return true;
}

/* True for a file the session may name: one inside its folder or a subfolder of it. */
static bool is_in_folder_tree(const Session *self, const char *full_path)
{
    return fs_is_inside(self->folder, full_path);
}

/*
 * Reads the path in `key` as a full path (malloc'd); NULL if it is missing or empty, or outside the folder tree (a session
 * from elsewhere must not open files outside the project it belongs to).
 */
static char *read_path(const Session *self, const KeyValueSection *section, const char *key)
{
    const char *stored = key_value_section_get(section, key);
    if (stored == NULL || stored[0] == '\0')
        return NULL;
    char *full_path = full_path_of(self, stored);
    if (!is_in_folder_tree(self, full_path))
    {
        free(full_path);
        return NULL;
    }
    return full_path;
}

/*
 * Reads the optional "read-only" key: "true", or "disk" if the file itself was read-only. Returns false if the value is
 * invalid.
 */
static bool read_access(const KeyValueSection *section, DocumentAccess *access)
{
    const char *value = key_value_section_get(section, "read-only");
    if (value == NULL)
    {
        *access = DOCUMENT_READ_WRITE;
        return true;
    }
    if (strcmp(value, "true") == 0)
    {
        *access = DOCUMENT_READ_ONLY;
        return true;
    }
    if (strcmp(value, "disk") == 0)
    {
        *access = DOCUMENT_READ_ONLY_DISK;
        return true;
    }
    return false;
}

/*
 * Reads the optional "wrap" key: "ruler" (the margin follows the ruler) or the last column, from 1 to MAX_COLUMN; without it,
 * typing doesn't wrap. Returns false if the value is invalid.
 */
static bool read_wrap(const KeyValueSection *section, SessionEntry *entry)
{
    entry->wraps = false;
    entry->wrap_margin = 0;
    const char *value = key_value_section_get(section, "wrap");
    if (value == NULL)
        return true;
    if (strcmp(value, "ruler") == 0)
    {
        entry->wraps = true;
        return true;
    }
    if (key_value_section_get_int(section, "wrap", 1, MAX_COLUMN, &entry->wrap_margin) != KEY_VALUE_VALID)
        return false;
    entry->wraps = true;
    return true;
}

/*
 * Reads the optional "tab_stops" key (added in format version 2, so that older Blites ignore it): the columns, from 1, as F10 tabs
 * takes them: "5 9 20", or "5" for even stops 4 apart. Without it, the buffer has --tab-width's. Returns false if it is invalid.
 */
static bool read_tab_stops(const KeyValueSection *section, SessionEntry *entry)
{
    entry->has_tab_stops = false;
    const char *value = key_value_section_get(section, "tab_stops");
    if (value == NULL)
        return true;
    int columns[TAB_STOPS_MAX + 1];
    int count = 0;
    const char *p = value;
    for (;;)
    {
        while (*p == ' ')
            p++;
        if (*p == '\0')
            break;
        if (count > TAB_STOPS_MAX || *p < '0' || *p > '9')
            return false;
        long column = 0;
        while (*p >= '0' && *p <= '9' && column <= TAB_STOPS_MAX_COLUMN)
            column = column * 10 + (*p++ - '0');
        if (*p != ' ' && *p != '\0')
            return false; /* not a number, or too many digits */
        columns[count++] = (int)column;
    }
    if (tab_stops_set_columns(&entry->tab_stops, columns, count) != TAB_STOPS_VALID)
        return false;
    entry->has_tab_stops = true;
    return true;
}

/*
 * A [buffer] section: the file, its cursor and scroll position, whether it is read-only, whether typing wraps its lines, and its
 * tab stops.
 * Returns false (and adds nothing) if it is damaged.
 */
static bool read_buffer(Session *self, const KeyValueSection *section)
{
    SessionEntry entry;
    if (!read_position(section, "line", MAX_LINE, &entry.line) || !read_position(section, "column", MAX_COLUMN, &entry.column) ||
        !read_position(section, "top", MAX_LINE, &entry.top_line) || !read_access(section, &entry.access) ||
        !read_wrap(section, &entry) || !read_tab_stops(section, &entry))
        return false;
    entry.full_path = read_path(self, section, "path");
    if (entry.full_path == NULL)
        return false;
    session_entry_list_add(&self->buffers, &entry);
    free(entry.full_path);
    return true;
}

static bool read_bookmark(Session *self, const KeyValueSection *section)
{
    int number;
    int line;
    int column;
    if (key_value_section_get_int(section, "number", 1, BOOKMARK_COUNT, &number) != KEY_VALUE_VALID ||
        !read_position(section, "line", MAX_LINE, &line) || !read_position(section, "column", MAX_COLUMN, &column))
        return false;
    char *path = read_path(self, section, "path");
    if (path == NULL)
        return false;
    SessionBookmark *bookmark = &self->bookmarks[number - 1];
    free(bookmark->full_path);
    bookmark->full_path = path;
    bookmark->line = line;
    bookmark->column = column;
    return true;
}

/* Parses a ratio written as "0." and 1 to 9 digits (independent of the C locale); returns false unless it is between 0 and 1. */
static bool parse_ratio(const char *text, double *ratio)
{
    if (text == NULL || text[0] != '0' || text[1] != '.')
        return false;
    long numerator = 0;
    long denominator = 1;
    int digits = 0;
    for (const char *p = text + 2; *p != '\0'; p++)
    {
        if (*p < '0' || *p > '9' || digits == 9)
            return false;
        numerator = numerator * 10 + (*p - '0');
        denominator *= 10;
        digits++;
    }
    if (digits == 0 || numerator == 0)
        return false;
    *ratio = (double)numerator / (double)denominator;
    return true;
}

static SessionLayoutNode *read_layout_node(const Session *self, const KeyValueSection *const *sections, int count, int *index,
                                           int depth);

static SessionLayoutNode *read_split(const Session *self, const KeyValueSection *section,
                                     const KeyValueSection *const *sections, int count, int *index, int depth)
{
    const char *direction = key_value_section_get(section, "direction");
    double ratio = 0.5;
    if (direction == NULL || (strcmp(direction, "side-by-side") != 0 && strcmp(direction, "stacked") != 0))
        return NULL;
    if (key_value_section_get(section, "ratio") != NULL && !parse_ratio(key_value_section_get(section, "ratio"), &ratio))
        return NULL;
    SessionLayoutNode *first = read_layout_node(self, sections, count, index, depth + 1);
    if (first == NULL)
        return NULL;
    SessionLayoutNode *second = read_layout_node(self, sections, count, index, depth + 1);
    if (second == NULL)
    {
        session_layout_node_free(first);
        return NULL;
    }
    return session_layout_node_new_split(strcmp(direction, "side-by-side") == 0, ratio, first, second);
}

static SessionLayoutNode *read_window(const Session *self, const KeyValueSection *section)
{
    int line;
    int column;
    int top_line;
    int left_column;
    bool is_current = false;
    if (!read_position(section, "line", MAX_LINE, &line) || !read_position(section, "column", MAX_COLUMN, &column) ||
        !read_position(section, "top", MAX_LINE, &top_line) || !read_position(section, "left", MAX_COLUMN, &left_column) ||
        key_value_section_get_yes_no(section, "current", &is_current) == KEY_VALUE_INVALID)
        return NULL;
    char *path = read_path(self, section, "path");
    SessionLayoutNode *node = session_layout_node_new_window(path != NULL ? path : "", line, column, top_line, left_column,
                                                             is_current);
    free(path);
    return node;
}

/* Reads the layout node at sections[*index] (a [split] followed by its two halves, or a [window]); NULL if it is damaged. */
static SessionLayoutNode *read_layout_node(const Session *self, const KeyValueSection *const *sections, int count, int *index,
                                           int depth)
{
    if (*index >= count || depth > MAX_LAYOUT_DEPTH)
        return NULL;
    const KeyValueSection *section = sections[(*index)++];
    if (strcmp(section->name, "split") == 0)
        return read_split(self, section, sections, count, index, depth);
    return read_window(self, section);
}

/* The layout from its [split] and [window] sections (in file order), or NULL if there is none or it is damaged. */
static SessionLayoutNode *read_layout(const Session *self, const KeyValueSection *const *sections, int count)
{
    if (count == 0)
        return NULL;
    int index = 0;
    SessionLayoutNode *root = read_layout_node(self, sections, count, &index, 0);
    if (root != NULL && index != count)
    {
        /* Sections left over: the tree does not add up. */
        session_layout_node_free(root);
        root = NULL;
    }
    return root;
}

/* The file's first [session] section if it is of the version this Blite writes, otherwise NULL. */
static const KeyValueSection *current_format_section(const KeyValueFile *file)
{
    int count = key_value_file_section_count(file);
    for (int i = 0; i < count; i++)
    {
        const KeyValueSection *section = key_value_file_section(file, i);
        if (strcmp(section->name, "session") == 0)
        {
            int version;
            bool is_current = key_value_section_get_int(section, "version", 1, INT_MAX, &version) == KEY_VALUE_VALID &&
                              version == SESSION_FORMAT_VERSION;
            return is_current ? section : NULL;
        }
    }
    return NULL;
}

static void read_file(Session *self, const KeyValueFile *file)
{
    const KeyValueSection *first = current_format_section(file);
    if (first == NULL)
        return; /* No session yet (a new, empty file), or one from another version: it is replaced at exit. */
    char *current = read_path(self, first, "current");
    if (current != NULL)
    {
        free(self->current_path);
        self->current_path = current;
    }
    bool is_zoomed;
    if (key_value_section_get_yes_no(first, "zoomed", &is_zoomed) == KEY_VALUE_VALID)
        self->is_zoomed = is_zoomed;
    int count = key_value_file_section_count(file);
    const KeyValueSection **layout_sections = mem_alloc(sizeof(KeyValueSection *) * (size_t)count);
    int layout_count = 0;
    for (int i = 0; i < count; i++)
    {
        const KeyValueSection *section = key_value_file_section(file, i);
        if (strcmp(section->name, "buffer") == 0)
            read_buffer(self, section);
        else if (strcmp(section->name, "bookmark") == 0)
            read_bookmark(self, section);
        else if (strcmp(section->name, "split") == 0 || strcmp(section->name, "window") == 0)
            layout_sections[layout_count++] = section;
        /* Other sections (settings, or from a later Blite) are not the session's; session_save keeps them. */
    }
    self->layout = read_layout(self, layout_sections, layout_count);
    free(layout_sections);
}

Session *session_new(const ConfigFile *project)
{
    if (project == NULL || config_file_problem(project) != NULL)
        return NULL; /* no project, or a file that could not be read and so must never be written */
    Session *self = mem_zalloc(sizeof(Session));
    self->folder = mem_strdup(config_file_folder(project));
    self->path = mem_strdup(config_file_path(project));
    self->current_path = mem_strdup("");
    session_entry_list_init(&self->buffers);
    read_file(self, config_file_contents(project));
    return self;
}

void session_free(Session *self)
{
    if (self == NULL)
        return;
    free(self->folder);
    free(self->path);
    free(self->current_path);
    session_entry_list_free(&self->buffers);
    session_layout_node_free(self->layout);
    clear_bookmarks(self);
    free(self);
}

const SessionEntryList *session_buffers(const Session *self)
{
    return &self->buffers;
}

const char *session_current_path(const Session *self)
{
    return self->current_path;
}

const SessionLayoutNode *session_layout(const Session *self)
{
    return self->layout;
}

bool session_is_zoomed(const Session *self)
{
    return self->is_zoomed;
}

const SessionBookmark *session_bookmark(const Session *self, int number)
{
    if (number < 1 || number > BOOKMARK_COUNT || self->bookmarks[number - 1].full_path == NULL)
        return NULL;
    return &self->bookmarks[number - 1];
}

/* ---- updating ---- */

/*
 * True if the session remembers the document: a file that exists on disk (not an unnamed buffer or a file never saved), inside
 * the session's folder tree.
 */
static bool is_remembered(const Session *self, const Document *document)
{
    const char *path = document_full_path(document);
    return path[0] != '\0' && is_in_folder_tree(self, path) && fs_file_exists(path);
}

static SessionLayoutNode *layout_of(const Session *self, const TileNode *node, const EditorWindow *current)
{
    if (tile_node_is_leaf(node))
    {
        const EditorWindow *window = node->window;
        const char *path = is_remembered(self, window->document) ? document_full_path(window->document) : "";
        return session_layout_node_new_window(path, window->cursor_line, window->cursor_column, window->top_line,
                                              window->left_column, window == current);
    }
    return session_layout_node_new_split(node->side_by_side, node->ratio, layout_of(self, node->first, current),
                                         layout_of(self, node->second, current));
}

void session_update(Session *self, const PointerList *documents, const Document *current, const WindowManager *windows,
                    const BookmarkTable *bookmarks)
{
    session_entry_list_clear(&self->buffers);
    /* If the current document is not remembered (a file outside the project, say), the previous one stays current if open. */
    const char *current_path = "";
    for (int i = 0; i < documents->length; i++)
    {
        Document *document = documents->data[i];
        if (!is_remembered(self, document))
            continue;
        const char *path = document_full_path(document);
        CursorPosition cursor = document_saved_cursor(document);
        SessionEntry entry = { (char *)path, cursor.line, cursor.column, document_saved_top_line(document),
                               document_access(document), document_wraps(document), document_wrap_margin(document),
                               document_tab_stops_chosen(document), *document_tab_stops(document)
                             };
        session_entry_list_add(&self->buffers, &entry);
        if (document == current || (current_path[0] == '\0' && file_names_same_path(path, self->current_path)))
            current_path = path;
    }
    char *new_current_path = mem_strdup(current_path);
    free(self->current_path);
    self->current_path = new_current_path;
    session_layout_node_free(self->layout);
    self->layout = window_manager_has_single_window(windows) ? NULL : layout_of(self, windows->root, windows->current);
    self->is_zoomed = windows->is_zoomed && self->layout != NULL;

    clear_bookmarks(self);
    for (int number = 1; number <= BOOKMARK_COUNT; number++)
    {
        const Bookmark *bookmark = &bookmarks->bookmarks[number - 1];
        if (bookmark->document != NULL && is_remembered(self, bookmark->document))
        {
            SessionBookmark *remembered = &self->bookmarks[number - 1];
            remembered->full_path = mem_strdup(document_full_path(bookmark->document));
            remembered->line = bookmark->line;
            remembered->column = bookmark->column;
        }
    }
}

/* ---- writing ---- */

static void write_path(const Session *self, KeyValueWriter *writer, const char *key, const char *full_path)
{
    char *stored = stored_path_of(self, full_path);
    key_value_writer_string(writer, key, stored);
    free(stored);
}

/* Writes a 0-based position counting from 1. */
static void write_position(KeyValueWriter *writer, const char *key, int value)
{
    key_value_writer_int(writer, key, value + 1);
}

static void write_buffer(const Session *self, KeyValueWriter *writer, const SessionEntry *entry)
{
    key_value_writer_section(writer, "buffer");
    write_path(self, writer, "path", entry->full_path);
    write_position(writer, "line", entry->line);
    write_position(writer, "column", entry->column);
    write_position(writer, "top", entry->top_line);
    if (entry->access != DOCUMENT_READ_WRITE)
        key_value_writer_word(writer, "read-only", entry->access == DOCUMENT_READ_ONLY_DISK ? "disk" : "true");
    if (entry->wraps && entry->wrap_margin > 0)
        key_value_writer_int(writer, "wrap", entry->wrap_margin);
    else if (entry->wraps)
        key_value_writer_word(writer, "wrap", "ruler");
    if (entry->has_tab_stops)
    {
        StringBuilder columns;
        sb_init(&columns);
        tab_stops_write(&entry->tab_stops, &columns);
        key_value_writer_string(writer, "tab_stops", sb_text(&columns));
        sb_free(&columns);
    }
}

/* "0." and RATIO_DECIMALS digits, independent of the C locale. */
static void write_ratio(KeyValueWriter *writer, double ratio)
{
    long scaled = (long)(ratio * RATIO_SCALE + 0.5);
    if (scaled < 1)
        scaled = 1;
    if (scaled > RATIO_SCALE - 1)
        scaled = RATIO_SCALE - 1;
    char text[16];
    snprintf(text, sizeof(text), "0.%0*ld", RATIO_DECIMALS, scaled);
    key_value_writer_word(writer, "ratio", text);
}

static void write_layout(const Session *self, KeyValueWriter *writer, const SessionLayoutNode *node)
{
    if (node->is_split)
    {
        key_value_writer_section(writer, "split");
        key_value_writer_word(writer, "direction", node->side_by_side ? "side-by-side" : "stacked");
        write_ratio(writer, node->ratio);
        write_layout(self, writer, node->first);
        write_layout(self, writer, node->second);
        return;
    }
    key_value_writer_section(writer, "window");
    if (node->full_path[0] != '\0')
        write_path(self, writer, "path", node->full_path);
    write_position(writer, "line", node->line);
    write_position(writer, "column", node->column);
    write_position(writer, "top", node->top_line);
    write_position(writer, "left", node->left_column);
    if (node->is_current)
        key_value_writer_yes_no(writer, "current", 1);
}

/*
 * Copies what is not the session's from the project file as it is now (`text`, parsed as `file`): the comments before the
 * first section and every other section, so changes made to them while Blite ran (in Blite itself, say) are kept.
 */
static void write_kept_text(KeyValueWriter *writer, const KeyValueFile *file, const char *text)
{
    if (!key_value_writer_block(writer, text, key_value_file_preamble_length(file)))
    {
        key_value_writer_comment(writer, "Blite project file.  Blite finds it in the folder it starts in or a folder above.");
        key_value_writer_comment(writer, "The session sections ([session], [buffer], [split], [window], [bookmark]) are");
        key_value_writer_comment(writer, "rewritten by Blite at exit; other sections and these comments are kept.  Lines and");
        key_value_writer_comment(writer, "columns count from 1.");
    }
    int count = key_value_file_section_count(file);
    for (int i = 0; i < count; i++)
    {
        const KeyValueSection *section = key_value_file_section(file, i);
        if (!is_session_section(section->name))
            key_value_writer_block(writer, text + section->text_start, section->text_end - section->text_start);
    }
}

static void write_session(const Session *self, KeyValueWriter *writer)
{
    key_value_writer_section(writer, "session");
    key_value_writer_int(writer, "version", SESSION_FORMAT_VERSION);
    if (self->current_path[0] != '\0')
        write_path(self, writer, "current", self->current_path);
    if (self->is_zoomed)
        key_value_writer_yes_no(writer, "zoomed", 1);
    for (int i = 0; i < self->buffers.length; i++)
        write_buffer(self, writer, &self->buffers.data[i]);
    if (self->layout != NULL)
        write_layout(self, writer, self->layout);
    for (int number = 1; number <= BOOKMARK_COUNT; number++)
    {
        const SessionBookmark *bookmark = session_bookmark(self, number);
        if (bookmark != NULL)
        {
            key_value_writer_section(writer, "bookmark");
            key_value_writer_int(writer, "number", number);
            write_path(self, writer, "path", bookmark->full_path);
            write_position(writer, "line", bookmark->line);
            write_position(writer, "column", bookmark->column);
        }
    }
}

static char *error_message(const char *action, const char *path)
{
    StringBuilder message;
    sb_init(&message);
    sb_append_format(&message, "cannot %s %s: %s", action, path, fs_last_error());
    return sb_take(&message);
}

int session_save(const Session *self, char **error)
{
    *error = NULL;
    if (!fs_file_exists(self->path))
        return 0; /* Deleted while Blite ran: a session is only kept on request. */
    size_t length;
    char *text = fs_read_all(self->path, &length);
    if (text == NULL)
    {
        *error = error_message("read", self->path); /* What it holds now is unknown: never overwrite it. */
        return -1;
    }
    KeyValueFile *file = key_value_file_parse(text, length);
    KeyValueWriter writer;
    key_value_writer_init(&writer);
    write_kept_text(&writer, file, text);
    write_session(self, &writer);
    key_value_file_free(file);
    free(text);
    int result = 0;
    if (fs_save_file(self->path, key_value_writer_text(&writer), key_value_writer_length(&writer)) != 0)
    {
        *error = error_message("write", self->path);
        result = -1;
    }
    key_value_writer_free(&writer);
    return result;
}
