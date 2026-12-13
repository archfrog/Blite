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
