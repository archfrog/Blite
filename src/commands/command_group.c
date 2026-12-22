#include "command_group.h"

#include "rendering/editor_renderer.h"

EditorWindow *command_window(const Editor *editor)
{
    return editor_current_window(editor);
}

Document *command_document(const Editor *editor)
{
    return editor_current_document(editor);
}

int command_text_rows(const Editor *editor)
{
    return editor_renderer_text_rows(editor->renderer, editor_current_window(editor));
}

bool command_can_change(Editor *editor)
{
    if (!document_is_read_only(editor_current_document(editor)))
    {
        return true;
    }
    status_bar_show_error(&editor->status, "Buffer is read-only.");
    return false;
}
