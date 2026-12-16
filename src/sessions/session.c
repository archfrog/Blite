#include "session.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/file_names.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "key_value_file.h"
#include "key_value_writer.h"
#include "platform/file_system.h"
#include "platform/process.h"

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
    char *folder;                  /* the project folder: the one holding the session file */
    char *problem;                 /* why the file could not be read, or NULL */
    KeyValueWriter preamble;       /* the comments before the first section, kept as they were */
    KeyValueWriter other_sections; /* sections that are not the session's (such as settings), kept as they were */
    SessionEntryList buffers;
    SessionEntryList positions;    /* the buffers first, then other files, most recently open first */
    char *current_path;
    SessionLayoutNode *layout;     /* NULL: a single window */
    int is_zoomed;
    SessionBookmark bookmarks[BOOKMARK_COUNT];
};

/* ---- paths ---- */

static char *full_path_of(const Session *session, const char *stored_path)
{
    char *native = mem_strdup(stored_path);
    for (char *p = native; *p != '\0'; p++)
    {
        if (*p == '/')
        {
            *p = fs_separator();
        }
    }
    char *joined = fs_is_rooted(native) ? mem_strdup(native) : fs_join(session->folder, native);
    char *full = fs_full_path(joined);
    free(joined);
    free(native);
    return full;
}

static char *stored_path_of(const Session *session, const char *full_path)
{
    char *relative = fs_relative_path(session->folder, full_path);
    for (char *p = relative; *p != '\0'; p++)
    {
        if (*p == fs_separator())
        {
            *p = '/';
        }
    }
    return relative;
}

static char *session_path(const Session *session)
{
    return fs_join(session->folder, SESSION_FILE_NAME);
}

/* True for the sections the session reads and rewrites; every other section of the file is kept as it was. */
static int is_session_section(const char *name)
{
    static const char *const names[] = { "session", "buffer", "file", "bookmark", "split", "window" };
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
    {
        if (strcmp(name, names[i]) == 0)
        {
            return 1;
        }
    }
    return 0;
}

/* ---- bookmarks ---- */

static void clear_bookmarks(Session *session)
{
    for (int i = 0; i < BOOKMARK_COUNT; i++)
    {
        free(session->bookmarks[i].full_path);
        session->bookmarks[i].full_path = NULL;
        session->bookmarks[i].line = 0;
        session->bookmarks[i].column = 0;
    }
}

/* ---- reading ---- */

/*
 * Reads a position key (written counting from 1, at most `maximum`) as a 0-based value; a missing key means the start.
 * Returns 0 if the value is invalid.
 */
static int read_position(const KeyValueSection *section, const char *key, int maximum, int *value)
{
    int number = 1;
    if (key_value_section_get_int(section, key, 1, maximum, &number) == KEY_VALUE_INVALID)
    {
        return 0;
    }
    *value = number - 1;
    return 1;
}

/* True for a file the session may name: one inside its folder or a subfolder of it. */
static int is_in_folder_tree(const Session *session, const char *full_path)
{
    return fs_is_inside(session->folder, full_path);
}

/*
 * Reads the path in `key` as a full path (malloc'd); NULL if it is missing or empty, or outside the folder tree (a session
 * from elsewhere must not open files outside the project it belongs to).
 */
static char *read_path(const Session *session, const KeyValueSection *section, const char *key)
{
    const char *stored = key_value_section_get(section, key);
    if (stored == NULL || stored[0] == '\0')
    {
        return NULL;
    }
    char *full_path = full_path_of(session, stored);
    if (!is_in_folder_tree(session, full_path))
    {
        free(full_path);
        return NULL;
    }
    return full_path;
}

/* A [buffer] or [file] section: the file and its cursor and scroll position. Returns 0 (and adds nothing) if it is damaged. */
static int read_entry(Session *session, const KeyValueSection *section, int is_buffer)
{
    int line;
    int column;
    int top_line;
    if (!read_position(section, "line", MAX_LINE, &line) || !read_position(section, "column", MAX_COLUMN, &column) ||
        !read_position(section, "top", MAX_LINE, &top_line))
    {
        return 0;
    }
    char *path = read_path(session, section, "path");
    if (path == NULL)
    {
        return 0;
    }
    if (is_buffer)
    {
        session_entry_list_add(&session->buffers, path, line, column, top_line);
    }
    session_entry_list_add(&session->positions, path, line, column, top_line);
    free(path);
    return 1;
}

static int read_bookmark(Session *session, const KeyValueSection *section)
{
    int number;
    int line;
    int column;
    if (key_value_section_get_int(section, "number", 1, BOOKMARK_COUNT, &number) != KEY_VALUE_VALID ||
        !read_position(section, "line", MAX_LINE, &line) || !read_position(section, "column", MAX_COLUMN, &column))
    {
        return 0;
    }
    char *path = read_path(session, section, "path");
    if (path == NULL)
    {
        return 0;
    }
    SessionBookmark *bookmark = &session->bookmarks[number - 1];
    free(bookmark->full_path);
    bookmark->full_path = path;
    bookmark->line = line;
    bookmark->column = column;
    return 1;
}

/* Parses a ratio written as "0." and 1 to 9 digits (independent of the C locale); returns 0 unless it is between 0 and 1. */
static int parse_ratio(const char *text, double *ratio)
{
    if (text == NULL || text[0] != '0' || text[1] != '.')
    {
        return 0;
    }
    long numerator = 0;
    long denominator = 1;
    int digits = 0;
    for (const char *p = text + 2; *p != '\0'; p++)
    {
        if (*p < '0' || *p > '9' || digits == 9)
        {
            return 0;
        }
        numerator = numerator * 10 + (*p - '0');
        denominator *= 10;
        digits++;
    }
    if (digits == 0 || numerator == 0)
    {
        return 0;
    }
    *ratio = (double)numerator / (double)denominator;
    return 1;
}

static SessionLayoutNode *read_layout_node(const Session *session, const KeyValueSection *const *sections, int count, int *index,
                                           int depth);

static SessionLayoutNode *read_split(const Session *session, const KeyValueSection *section,
                                     const KeyValueSection *const *sections, int count, int *index, int depth)
{
    const char *direction = key_value_section_get(section, "direction");
    double ratio = 0.5;
    if (direction == NULL || (strcmp(direction, "side-by-side") != 0 && strcmp(direction, "stacked") != 0))
    {
        return NULL;
    }
    if (key_value_section_get(section, "ratio") != NULL && !parse_ratio(key_value_section_get(section, "ratio"), &ratio))
    {
        return NULL;
    }
    SessionLayoutNode *first = read_layout_node(session, sections, count, index, depth + 1);
    if (first == NULL)
    {
        return NULL;
    }
    SessionLayoutNode *second = read_layout_node(session, sections, count, index, depth + 1);
    if (second == NULL)
    {
        session_layout_node_free(first);
        return NULL;
    }
    return session_layout_node_new_split(strcmp(direction, "side-by-side") == 0, ratio, first, second);
}

static SessionLayoutNode *read_window(const Session *session, const KeyValueSection *section)
{
    int line;
    int column;
    int top_line;
    int left_column;
    int is_current = 0;
    if (!read_position(section, "line", MAX_LINE, &line) || !read_position(section, "column", MAX_COLUMN, &column) ||
        !read_position(section, "top", MAX_LINE, &top_line) || !read_position(section, "left", MAX_COLUMN, &left_column) ||
        key_value_section_get_yes_no(section, "current", &is_current) == KEY_VALUE_INVALID)
    {
        return NULL;
    }
    char *path = read_path(session, section, "path");
    SessionLayoutNode *node = session_layout_node_new_window(path != NULL ? path : "", line, column, top_line, left_column,
                                                             is_current);
    free(path);
    return node;
}

/* Reads the layout node at sections[*index] (a [split] followed by its two halves, or a [window]); NULL if it is damaged. */
static SessionLayoutNode *read_layout_node(const Session *session, const KeyValueSection *const *sections, int count, int *index,
                                           int depth)
{
    if (*index >= count || depth > MAX_LAYOUT_DEPTH)
    {
        return NULL;
    }
    const KeyValueSection *section = sections[(*index)++];
    if (strcmp(section->name, "split") == 0)
    {
        return read_split(session, section, sections, count, index, depth);
    }
    return read_window(session, section);
}

/* The layout from its [split] and [window] sections (in file order), or NULL if there is none or it is damaged. */
static SessionLayoutNode *read_layout(const Session *session, const KeyValueSection *const *sections, int count)
{
    if (count == 0)
    {
        return NULL;
    }
    int index = 0;
    SessionLayoutNode *root = read_layout_node(session, sections, count, &index, 0);
    if (root != NULL && index != count)
    {
        /* Sections left over: the tree does not add up. */
        session_layout_node_free(root);
        root = NULL;
    }
    return root;
}

/* The file's first [session] section if it is of the version this blite writes, otherwise NULL. */
static const KeyValueSection *current_format_section(const KeyValueFile *file)
{
    int count = key_value_file_section_count(file);
    for (int i = 0; i < count; i++)
    {
        const KeyValueSection *section = key_value_file_section(file, i);
        if (strcmp(section->name, "session") == 0)
        {
            int version;
            int is_current = key_value_section_get_int(section, "version", 1, INT_MAX, &version) == KEY_VALUE_VALID &&
                             version == SESSION_FORMAT_VERSION;
            return is_current ? section : NULL;
        }
    }
    return NULL;
}

/* Keeps the preamble and the sections that are not the session's, to write them back unchanged. */
static void keep_other_text(Session *session, const KeyValueFile *file, const char *text)
{
    key_value_writer_block(&session->preamble, text, key_value_file_preamble_length(file));
    int count = key_value_file_section_count(file);
    for (int i = 0; i < count; i++)
    {
        const KeyValueSection *section = key_value_file_section(file, i);
        if (!is_session_section(section->name))
        {
            key_value_writer_block(&session->other_sections, text + section->text_start,
                                   section->text_end - section->text_start);
        }
    }
}

static void read_file(Session *session, const KeyValueFile *file)
{
    const KeyValueSection *first = current_format_section(file);
    if (first == NULL)
    {
        return; /* no session yet (a new, empty file), or one from another version: it is replaced at exit */
    }
    char *current = read_path(session, first, "current");
    if (current != NULL)
    {
        free(session->current_path);
        session->current_path = current;
    }
    int is_zoomed;
    if (key_value_section_get_yes_no(first, "zoomed", &is_zoomed) == KEY_VALUE_VALID)
    {
        session->is_zoomed = is_zoomed;
    }
    int count = key_value_file_section_count(file);
    const KeyValueSection **layout_sections = mem_alloc(sizeof(KeyValueSection *) * (size_t)count);
    int layout_count = 0;
    for (int i = 0; i < count; i++)
    {
        const KeyValueSection *section = key_value_file_section(file, i);
        if (strcmp(section->name, "buffer") == 0 || strcmp(section->name, "file") == 0)
        {
            read_entry(session, section, strcmp(section->name, "buffer") == 0);
        }
        else if (strcmp(section->name, "bookmark") == 0)
        {
            read_bookmark(session, section);
        }
        else if (strcmp(section->name, "split") == 0 || strcmp(section->name, "window") == 0)
        {
            layout_sections[layout_count++] = section;
        }
        /* Other sections (settings, or from a later blite) are kept by keep_other_text. */
    }
    session->layout = read_layout(session, layout_sections, layout_count);
    free(layout_sections);
}

/* Reads the session file in `folder`, which exists. */
static Session *session_load(const char *folder)
{
    Session *session = mem_zalloc(sizeof(Session));
    session->folder = mem_strdup(folder);
    session->current_path = mem_strdup("");
    session_entry_list_init(&session->buffers);
    session_entry_list_init(&session->positions);
    key_value_writer_init(&session->preamble);
    key_value_writer_init(&session->other_sections);
    char *path = session_path(session);
    size_t length;
    char *text = fs_read_all(path, &length);
    if (text == NULL)
    {
        /* Not saved at exit either: what the file holds is unknown and must not be overwritten. */
        StringBuilder problem;
        sb_init(&problem);
        sb_append_format(&problem, "Cannot read %s (%s); the session will not be saved.", path, fs_last_error());
        session->problem = sb_take(&problem);
        free(path);
        return session;
    }
    free(path);
    KeyValueFile *file = key_value_file_parse(text, length);
    keep_other_text(session, file, text);
    read_file(session, file);
    key_value_file_free(file);
    free(text);
    return session;
}

Session *session_find(const char *folder)
{
    char *candidate = fs_full_path(folder);
    for (;;)
    {
        char *path = fs_join(candidate, SESSION_FILE_NAME);
        int found = fs_file_exists(path);
        free(path);
        if (found)
        {
            Session *session = session_load(candidate);
            free(candidate);
            return session;
        }
        char *parent = fs_parent_folder(candidate);
        free(candidate);
        if (parent == NULL)
        {
            return NULL; /* searched up to the root */
        }
        candidate = parent;
    }
}

const char *session_folder(const Session *session)
{
    return session->folder;
}

const char *session_problem(const Session *session)
{
    return session->problem;
}

void session_free(Session *session)
{
    if (session == NULL)
    {
        return;
    }
    free(session->folder);
    free(session->problem);
    key_value_writer_free(&session->preamble);
    key_value_writer_free(&session->other_sections);
    free(session->current_path);
    session_entry_list_free(&session->buffers);
    session_entry_list_free(&session->positions);
    session_layout_node_free(session->layout);
    clear_bookmarks(session);
    free(session);
}

const SessionEntryList *session_buffers(const Session *session)
{
    return &session->buffers;
}

const char *session_current_path(const Session *session)
{
    return session->current_path;
}

const SessionLayoutNode *session_layout(const Session *session)
{
    return session->layout;
}

int session_is_zoomed(const Session *session)
{
    return session->is_zoomed;
}

const SessionBookmark *session_bookmark(const Session *session, int number)
{
    if (number < 1 || number > BOOKMARK_COUNT || session->bookmarks[number - 1].full_path == NULL)
    {
        return NULL;
    }
    return &session->bookmarks[number - 1];
}

static const SessionEntry *find(const Session *session, const char *full_path)
{
    for (int i = 0; i < session->positions.length; i++)
    {
        if (file_names_same_path(session->positions.data[i].full_path, full_path))
        {
            return &session->positions.data[i];
        }
    }
    return NULL;
}

void session_restore_position(const Session *session, Document *document)
{
    if (document_full_path(document)[0] == '\0')
    {
        return;
    }
    const SessionEntry *entry = find(session, document_full_path(document));
    if (entry != NULL)
    {
        document_set_saved_cursor(document, cursor_position(entry->line, entry->column));
        document_set_saved_top_line(document, entry->top_line);
    }
}

/* ---- updating ---- */

/*
 * True if the session remembers the document: a file that exists on disk (not an unnamed buffer or a file never saved), inside
 * the session's folder tree.
 */
static int is_remembered(const Session *session, const Document *document)
{
    const char *path = document_full_path(document);
    return path[0] != '\0' && is_in_folder_tree(session, path) && fs_file_exists(path);
}

static int list_contains(const SessionEntryList *list, const char *full_path)
{
    for (int i = 0; i < list->length; i++)
    {
        if (file_names_same_path(list->data[i].full_path, full_path))
        {
            return 1;
        }
    }
    return 0;
}

static SessionLayoutNode *layout_of(const Session *session, const TileNode *node, const EditorWindow *current)
{
    if (tile_node_is_leaf(node))
    {
        const EditorWindow *window = node->window;
        const char *path = is_remembered(session, window->document) ? document_full_path(window->document) : "";
        return session_layout_node_new_window(path, window->cursor_line, window->cursor_column, window->top_line,
                                              window->left_column, window == current);
    }
    return session_layout_node_new_split(node->side_by_side, node->ratio, layout_of(session, node->first, current),
                                         layout_of(session, node->second, current));
}

void session_remember(Session *session, const Document *document)
{
    if (!is_remembered(session, document))
    {
        return;
    }
    const char *path = document_full_path(document);
    for (int i = session->positions.length - 1; i >= 0; i--)
    {
        if (file_names_same_path(session->positions.data[i].full_path, path))
        {
            session_entry_list_remove_at(&session->positions, i);
        }
    }
    CursorPosition cursor = document_saved_cursor(document);
    session_entry_list_insert(&session->positions, 0, path, cursor.line, cursor.column, document_saved_top_line(document));
}

void session_update(Session *session, const PointerList *documents, const Document *current, const WindowManager *windows,
                    const BookmarkTable *bookmarks)
{
    session_entry_list_clear(&session->buffers);
    free(session->current_path);
    session->current_path = mem_strdup("");
    SessionEntryList updated;
    session_entry_list_init(&updated);
    for (int i = 0; i < documents->length; i++)
    {
        Document *document = documents->data[i];
        if (!is_remembered(session, document))
        {
            continue;
        }
        const char *path = document_full_path(document);
        CursorPosition cursor = document_saved_cursor(document);
        int top = document_saved_top_line(document);
        session_entry_list_add(&session->buffers, path, cursor.line, cursor.column, top);
        session_entry_list_add(&updated, path, cursor.line, cursor.column, top);
        if (document == current)
        {
            free(session->current_path);
            session->current_path = mem_strdup(path);
        }
    }
    /* Keep the positions of files that are no longer open, most recently open first, as long as the files exist. */
    for (int i = 0; i < session->positions.length; i++)
    {
        const SessionEntry *old = &session->positions.data[i];
        if (!list_contains(&updated, old->full_path) && is_in_folder_tree(session, old->full_path) &&
            fs_file_exists(old->full_path))
        {
            session_entry_list_add(&updated, old->full_path, old->line, old->column, old->top_line);
        }
    }
    session_entry_list_free(&session->positions);
    session->positions = updated;

    session_layout_node_free(session->layout);
    session->layout = window_manager_has_single_window(windows) ? NULL : layout_of(session, windows->root, windows->current);
    session->is_zoomed = windows->is_zoomed && session->layout != NULL;

    clear_bookmarks(session);
    for (int number = 1; number <= BOOKMARK_COUNT; number++)
    {
        const Bookmark *bookmark = &bookmarks->bookmarks[number - 1];
        if (bookmark->document != NULL && is_remembered(session, bookmark->document))
        {
            SessionBookmark *remembered = &session->bookmarks[number - 1];
            remembered->full_path = mem_strdup(document_full_path(bookmark->document));
            remembered->line = bookmark->line;
            remembered->column = bookmark->column;
        }
    }
}

/* ---- writing ---- */

static void write_path(const Session *session, KeyValueWriter *writer, const char *key, const char *full_path)
{
    char *stored = stored_path_of(session, full_path);
    key_value_writer_string(writer, key, stored);
    free(stored);
}

/* Writes a 0-based position counting from 1. */
static void write_position(KeyValueWriter *writer, const char *key, int value)
{
    key_value_writer_int(writer, key, value + 1);
}

static void write_entry(const Session *session, KeyValueWriter *writer, const char *section, const SessionEntry *entry)
{
    key_value_writer_section(writer, section);
    write_path(session, writer, "path", entry->full_path);
    write_position(writer, "line", entry->line);
    write_position(writer, "column", entry->column);
    write_position(writer, "top", entry->top_line);
}

/* "0." and RATIO_DECIMALS digits, independent of the C locale. */
static void write_ratio(KeyValueWriter *writer, double ratio)
{
    long scaled = (long)(ratio * RATIO_SCALE + 0.5);
    if (scaled < 1)
    {
        scaled = 1;
    }
    if (scaled > RATIO_SCALE - 1)
    {
        scaled = RATIO_SCALE - 1;
    }
    char text[16];
    snprintf(text, sizeof(text), "0.%0*ld", RATIO_DECIMALS, scaled);
    key_value_writer_word(writer, "ratio", text);
}

static void write_layout(const Session *session, KeyValueWriter *writer, const SessionLayoutNode *node)
{
    if (node->is_split)
    {
        key_value_writer_section(writer, "split");
        key_value_writer_word(writer, "direction", node->side_by_side ? "side-by-side" : "stacked");
        write_ratio(writer, node->ratio);
        write_layout(session, writer, node->first);
        write_layout(session, writer, node->second);
        return;
    }
    key_value_writer_section(writer, "window");
    if (node->full_path[0] != '\0')
    {
        write_path(session, writer, "path", node->full_path);
    }
    write_position(writer, "line", node->line);
    write_position(writer, "column", node->column);
    write_position(writer, "top", node->top_line);
    write_position(writer, "left", node->left_column);
    if (node->is_current)
    {
        key_value_writer_yes_no(writer, "current", 1);
    }
}

static void write_session(const Session *session, KeyValueWriter *writer)
{
    if (!key_value_writer_block(writer, key_value_writer_text(&session->preamble), key_value_writer_length(&session->preamble)))
    {
        key_value_writer_comment(writer, "BRIEF Lite project file.  blite finds it in the folder it starts in or a folder above.");
        key_value_writer_comment(writer, "The session sections ([session], [buffer], [split], [window], [bookmark], [file]) are");
        key_value_writer_comment(writer, "rewritten by blite at exit; other sections and these comments are kept.  Lines and");
        key_value_writer_comment(writer, "columns count from 1.");
    }
    key_value_writer_block(writer, key_value_writer_text(&session->other_sections),
                           key_value_writer_length(&session->other_sections));
    key_value_writer_section(writer, "session");
    key_value_writer_int(writer, "version", SESSION_FORMAT_VERSION);
    if (session->current_path[0] != '\0')
    {
        write_path(session, writer, "current", session->current_path);
    }
    if (session->is_zoomed)
    {
        key_value_writer_yes_no(writer, "zoomed", 1);
    }
    for (int i = 0; i < session->buffers.length; i++)
    {
        write_entry(session, writer, "buffer", &session->buffers.data[i]);
    }
    if (session->layout != NULL)
    {
        write_layout(session, writer, session->layout);
    }
    for (int number = 1; number <= BOOKMARK_COUNT; number++)
    {
        const SessionBookmark *bookmark = session_bookmark(session, number);
        if (bookmark != NULL)
        {
            key_value_writer_section(writer, "bookmark");
            key_value_writer_int(writer, "number", number);
            write_path(session, writer, "path", bookmark->full_path);
            write_position(writer, "line", bookmark->line);
            write_position(writer, "column", bookmark->column);
        }
    }
    for (int i = 0; i < session->positions.length; i++)
    {
        const SessionEntry *entry = &session->positions.data[i];
        if (!list_contains(&session->buffers, entry->full_path))
        {
            write_entry(session, writer, "file", entry);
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

int session_save(const Session *session, char **error)
{
    *error = NULL;
    char *path = session_path(session);
    int exists = fs_file_exists(path);
    free(path);
    if (session->problem != NULL || !exists)
    {
        return 0; /* unreadable (see session_load), or deleted while blite ran: a session is only kept on request */
    }
    KeyValueWriter writer;
    key_value_writer_init(&writer);
    write_session(session, &writer);
    path = session_path(session);
    StringBuilder temporary_name;
    sb_init(&temporary_name);
    sb_append_format(&temporary_name, "%s.%lu.tmp", SESSION_FILE_NAME, process_id());
    char *temporary = fs_join(session->folder, sb_text(&temporary_name));
    sb_free(&temporary_name);
    int result = 0;
    if (fs_write_all(temporary, key_value_writer_text(&writer), key_value_writer_length(&writer)) != 0)
    {
        *error = error_message("write", temporary);
        result = -1;
    }
    else if (fs_replace_file(temporary, path) != 0)
    {
        *error = error_message("replace", path);
        result = -1;
    }
    if (result != 0)
    {
        fs_delete_file(temporary);
    }
    free(temporary);
    free(path);
    key_value_writer_free(&writer);
    return result;
}
