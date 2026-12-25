#include "ui_theme.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "imgui.h"
#include "imgui_internal.h"

// Respects the current style alpha (disabled state, fades).
static ImU32 U32(const ImVec4 &c) { return ImGui::GetColorU32(c); }

static ImVec4 WithAlpha(const ImVec4 &c, float a)
{
    return ImVec4(c.x, c.y, c.z, a);
}

static ImFont *g_regular = nullptr;
static ImFont *g_semibold = nullptr;

void ApplyCustomTheme()
{
    ImGuiStyle &style = ImGui::GetStyle();
    ImGui::StyleColorsDark();

    style.WindowRounding = 0.0f;
    style.ChildRounding = 0.0f;
    style.FrameRounding = 4.0f;
    style.PopupRounding = 4.0f;
    style.GrabRounding = 4.0f;
    style.ScrollbarRounding = 4.0f;
    style.TabRounding = 0.0f;
    style.WindowPadding = ImVec2(16.0f, 14.0f);
    style.FramePadding = ImVec2(12.0f, 7.0f);
    style.ItemSpacing = ImVec2(10.0f, 8.0f);
    style.ItemInnerSpacing = ImVec2(8.0f, 4.0f);
    style.ScrollbarSize = 10.0f;
    style.WindowBorderSize = 0.0f;
    style.ChildBorderSize = 0.0f;
    style.PopupBorderSize = 1.0f;
    style.FrameBorderSize = 0.0f;

    const ImVec4 none(0, 0, 0, 0);
    ImVec4 *c = style.Colors;
    c[ImGuiCol_Text] = Theme::Text;
    c[ImGuiCol_TextDisabled] = Theme::TextDim;
    c[ImGuiCol_WindowBg] = Theme::Panel;
    c[ImGuiCol_ChildBg] = none;
    c[ImGuiCol_PopupBg] = Theme::AddPanel;
    c[ImGuiCol_Border] = WithAlpha(Theme::Outline, 0.5f);
    c[ImGuiCol_MenuBarBg] = Theme::Panel;
    c[ImGuiCol_TitleBg] = Theme::AddPanel;
    c[ImGuiCol_TitleBgActive] = Theme::AddPanel;
    c[ImGuiCol_FrameBg] = Theme::Panel;
    c[ImGuiCol_FrameBgHovered] = Theme::Hover;
    c[ImGuiCol_FrameBgActive] = Theme::Panel;
    c[ImGuiCol_Button] = none;
    c[ImGuiCol_ButtonHovered] = Theme::Hover;
    c[ImGuiCol_ButtonActive] = Theme::Canvas;
    c[ImGuiCol_Header] = Theme::Hover;
    c[ImGuiCol_HeaderHovered] = Theme::Hover;
    c[ImGuiCol_HeaderActive] = Theme::Canvas;
    c[ImGuiCol_Separator] = WithAlpha(Theme::Outline, 0.4f);
    c[ImGuiCol_SeparatorHovered] = Theme::Outline;
    c[ImGuiCol_SeparatorActive] = Theme::Text;
    c[ImGuiCol_CheckMark] = Theme::Text;
    c[ImGuiCol_SliderGrab] = Theme::Outline;
    c[ImGuiCol_SliderGrabActive] = Theme::Text;
    c[ImGuiCol_ScrollbarBg] = none;
    c[ImGuiCol_ScrollbarGrab] = WithAlpha(Theme::Outline, 0.45f);
    c[ImGuiCol_ScrollbarGrabHovered] = WithAlpha(Theme::Outline, 0.75f);
    c[ImGuiCol_ScrollbarGrabActive] = Theme::Outline;
    c[ImGuiCol_Tab] = Theme::Panel;
    c[ImGuiCol_TabHovered] = Theme::Hover;
    c[ImGuiCol_TextSelectedBg] = WithAlpha(Theme::Outline, 0.6f);
    c[ImGuiCol_NavCursor] = Theme::Text;
    c[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, 0.5f);
    c[ImGuiCol_DragDropTarget] = Theme::Text;
    c[ImGuiCol_DragDropTargetBg] = none;
}

// -----------------------------------------------------------------------------
// Text
// -----------------------------------------------------------------------------

float Ui(float size) { return size * ImGui::GetStyle().FontSizeBase / 24.0f; }

void SetAppFonts(ImFont *regular, ImFont *semibold)
{
    g_regular = regular;
    g_semibold = semibold;
}

void PushText(TextStyle style)
{
    ImFont *font = g_regular;
    float scale = 1.0f;
    switch (style)
    {
    case TextStyle::Body:
        break;
    case TextStyle::Secondary:
        scale = 14.0f / 16.0f;
        break;
    case TextStyle::PanelTitle:
        font = g_semibold;
        scale = 19.0f / 16.0f;
        break;
    case TextStyle::SetlistName:
        font = g_semibold;
        scale = 25.0f / 16.0f;
        break;
    case TextStyle::Strong:
        font = g_semibold;
        break;
    case TextStyle::RowTitle:
        font = g_semibold;
        scale = 18.0f / 16.0f;
        break;
    case TextStyle::Bar:
        scale = 18.0f / 16.0f;
        break;
    case TextStyle::BarStrong:
        font = g_semibold;
        scale = 18.0f / 16.0f;
        break;
    }
    ImGui::PushFont(font, ImGui::GetStyle().FontSizeBase * scale);
}

void PopText() { ImGui::PopFont(); }

std::string FitText(const std::string &text, float width)
{
    if (ImGui::CalcTextSize(text.c_str()).x <= width)
        return text;

    static const char *kEllipsis = "\xE2\x80\xA6";
    const float room = width - ImGui::CalcTextSize(kEllipsis).x;
    if (room <= 0.0f)
        return "";
    // CalcTextSizeA only ever stops between whole characters.
    const char *begin = text.c_str();
    const char *cut = begin;
    ImGui::GetFont()->CalcTextSizeA(ImGui::GetFontSize(), room, 0.0f, begin,
                                    begin + text.size(), &cut);
    while (cut > begin && cut[-1] == ' ')
        cut--;
    return std::string(begin, cut) + kEllipsis;
}

bool TextClipped(ImDrawList *dl, ImVec2 pos, float maxWidth, ImU32 color,
                 const char *text)
{
    const std::string fitted = FitText(text, maxWidth);
    dl->AddText(pos, color, fitted.c_str());
    return fitted != text;
}

// -----------------------------------------------------------------------------
// Buttons
// -----------------------------------------------------------------------------

static bool ColoredButton(const char *label, const ImVec2 &size,
                          const ImVec4 &fill, const ImVec4 &hover,
                          const ImVec4 &text, const ImVec4 *outline,
                          Icon icon = Icon::None)
{
    ImGui::PushStyleColor(ImGuiCol_Button, fill);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, WithAlpha(hover, 0.8f));
    ImGui::PushStyleColor(ImGuiCol_Text, text);
    if (outline)
    {
        ImGui::PushStyleColor(ImGuiCol_Border, *outline);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    }
    bool clicked = false;
    if (icon == Icon::None)
    {
        clicked = ImGui::Button(label, size);
    }
    else
    {
        clicked = ImGui::Button((std::string("##") + label).c_str(),
                                ImVec2(size.x > 0.0f ? size.x
                                                     : ButtonWidth(label, icon),
                                       size.y));
        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        const ImVec2 ts = ImGui::CalcTextSize(label);
        const float iconW = Ui(24.0f);
        const float x = (min.x + max.x - ts.x - iconW) * 0.5f;
        const float y = (min.y + max.y) * 0.5f;
        ImDrawList *dl = ImGui::GetWindowDrawList();
        DrawIcon(dl, icon, ImVec2(x + Ui(8.0f), y), Ui(17.0f), U32(text));
        dl->AddText(ImVec2(x + iconW, y - ts.y * 0.5f), U32(text), label);
    }
    if (outline)
    {
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();
    }
    ImGui::PopStyleColor(4);
    return clicked;
}

float ButtonWidth(const char *label, Icon icon)
{
    return ImGui::CalcTextSize(label).x + Ui(38.0f) +
           (icon == Icon::None ? 0.0f : Ui(24.0f));
}

bool PrimaryButton(const char *label, const ImVec2 &size, Icon icon)
{
    return ColoredButton(label, size, Theme::Text, ImVec4(1, 1, 1, 1),
                         Theme::Panel, nullptr, icon);
}

bool SecondaryButton(const char *label, const ImVec2 &size, Icon icon)
{
    return ColoredButton(label, size, ImVec4(0, 0, 0, 0), Theme::Hover,
                         Theme::Text, &Theme::Outline, icon);
}

bool DangerButton(const char *label, const ImVec2 &size)
{
    return ColoredButton(label, size, ImVec4(0, 0, 0, 0), Theme::Hover,
                         Theme::Danger, &Theme::Danger);
}

bool TextButton(const char *label, const ImVec4 &color)
{
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                        ImVec2(6.0f, ImGui::GetStyle().FramePadding.y));
    const bool clicked = ColoredButton(label, ImVec2(0, 0), ImVec4(0, 0, 0, 0),
                                       Theme::Hover, color, nullptr);
    ImGui::PopStyleVar();
    return clicked;
}

void TooltipIfHovered(const char *text)
{
    if (text && text[0] != '\0' &&
        ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip |
                             ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", text);
}

// -----------------------------------------------------------------------------
// Icons
// -----------------------------------------------------------------------------

void DrawIcon(ImDrawList *dl, Icon icon, ImVec2 c, float size, ImU32 col)
{
    // Drawn on a 16-unit grid with one stroke width.
    const float u = size / 16.0f;
    const float stroke = (std::max)(1.25f, 1.6f * u);
    const auto at = [&](float x, float y) {
        return ImVec2(c.x + (x - 8.0f) * u, c.y + (y - 8.0f) * u);
    };
    const auto line = [&](ImVec2 p, ImVec2 q) { dl->AddLine(p, q, col, stroke); };
    const auto chevron = [&](ImVec2 p, ImVec2 q, ImVec2 r) {
        const ImVec2 points[3] = {p, q, r};
        dl->AddPolyline(points, 3, col, 0, stroke);
    };
    const auto dot = [&](float x, float y) {
        dl->AddCircleFilled(at(x, y), (std::max)(1.0f, 1.3f * u), col);
    };

    switch (icon)
    {
    case Icon::None:
        break;
    case Icon::Prev:
        chevron(at(10, 3), at(5, 8), at(10, 13));
        break;
    case Icon::Next:
        chevron(at(6, 3), at(11, 8), at(6, 13));
        break;
    case Icon::Down:
        chevron(at(3, 6), at(8, 11), at(13, 6));
        break;
    case Icon::Close:
        line(at(4, 4), at(12, 12));
        line(at(4, 12), at(12, 4));
        break;
    case Icon::Panel:
        dl->AddRect(at(1.5f, 3), at(14.5f, 13), col, 1.5f * u, 0, stroke);
        line(at(6, 3), at(6, 13));
        break;
    case Icon::Details:
        dl->AddRect(at(1.5f, 3), at(14.5f, 13), col, 1.5f * u, 0, stroke);
        line(at(10, 3), at(10, 13));
        break;
    case Icon::Thumbnails:
        for (float x : {2.0f, 9.0f})
        {
            for (float y : {2.0f, 9.0f})
                dl->AddRect(at(x, y), at(x + 5.0f, y + 5.0f), col, 0.8f * u, 0,
                            stroke);
        }
        break;
    case Icon::Folder:
    {
        const ImVec2 points[6] = {at(1.5f, 13), at(1.5f, 3),  at(6, 3),
                                  at(8, 5),     at(14.5f, 5), at(14.5f, 13)};
        dl->AddPolyline(points, 6, col, ImDrawFlags_Closed, stroke);
        break;
    }
    case Icon::List:
        line(at(2.5f, 4), at(13.5f, 4));
        line(at(2.5f, 8), at(13.5f, 8));
        line(at(2.5f, 12), at(9.5f, 12));
        break;
    case Icon::Note:
        dl->AddRect(at(3, 1.5f), at(13, 14.5f), col, 1.2f * u, 0, stroke);
        line(at(5.5f, 5), at(10.5f, 5));
        line(at(5.5f, 8), at(10.5f, 8));
        line(at(5.5f, 11), at(8.5f, 11));
        break;
    case Icon::Plus:
        line(at(3, 8), at(13, 8));
        line(at(8, 3), at(8, 13));
        break;
    case Icon::Minus:
        line(at(3, 8), at(13, 8));
        break;
    case Icon::Search:
        dl->AddCircle(at(7, 7), 4.2f * u, col, 0, stroke);
        line(at(10.2f, 10.2f), at(13.5f, 13.5f));
        break;
    case Icon::Grip:
        for (float y : {4.0f, 8.0f, 12.0f})
        {
            dot(6, y);
            dot(10, y);
        }
        break;
    case Icon::More:
        dot(2.5f, 8);
        dot(8, 8);
        dot(13.5f, 8);
        break;
    }
}

bool IconButton(const char *id, Icon icon, const char *tooltip, bool active,
                float size)
{
    if (size <= 0.0f)
        size = ImGui::GetFrameHeight();

    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton(id, ImVec2(size, size));
    const bool lit = ImGui::IsItemHovered() || ImGui::IsItemActive();
    const ImVec2 max(pos.x + size, pos.y + size);
    ImDrawList *dl = ImGui::GetWindowDrawList();
    if (lit)
        dl->AddRectFilled(pos, max, U32(Theme::Hover), 4.0f);
    if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)
        dl->AddRect(pos, max, U32(Theme::Text), 4.0f);
    DrawIcon(dl, icon, ImVec2(pos.x + size * 0.5f, pos.y + size * 0.5f),
             Ui(18.0f), U32(lit || active ? Theme::Text : Theme::TextDim));
    TooltipIfHovered(tooltip);
    return clicked;
}

// -----------------------------------------------------------------------------
// Widgets
// -----------------------------------------------------------------------------

bool SearchField(const char *id, const char *hint, char *buf, size_t bufSize,
                 float width)
{
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float h = ImGui::GetFrameHeight();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                        ImVec2(h, ImGui::GetStyle().FramePadding.y));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushStyleColor(ImGuiCol_Border, Theme::Outline);
    // While typing, the caret is enough; no second outline.
    const bool typing = ImGui::GetActiveID() == ImGui::GetID(id);
    ImGui::PushStyleColor(ImGuiCol_NavCursor,
                          typing ? ImVec4(0, 0, 0, 0) : Theme::Text);
    ImGui::SetNextItemWidth(width);
    const bool changed = ImGui::InputTextWithHint(id, hint, buf, bufSize);
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(2);
    DrawIcon(ImGui::GetWindowDrawList(), Icon::Search,
             ImVec2(pos.x + h * 0.52f, pos.y + h * 0.5f), Ui(17.0f),
             U32(Theme::TextDim));
    return changed;
}

// -----------------------------------------------------------------------------
// std::string text inputs
// -----------------------------------------------------------------------------

namespace
{
int StdStringResizeCallback(ImGuiInputTextCallbackData *data)
{
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize)
    {
        auto *str = static_cast<std::string *>(data->UserData);
        str->resize(static_cast<size_t>(data->BufTextLen));
        data->Buf = str->data();
    }
    return 0;
}
} // namespace

static bool InputTextStd(const char *label, std::string &value,
                  ImGuiInputTextFlags flags)
{
    flags |= ImGuiInputTextFlags_CallbackResize;
    return ImGui::InputText(label, value.data(), value.capacity() + 1, flags,
                            StdStringResizeCallback, &value);
}

// -----------------------------------------------------------------------------
// Editable text
// -----------------------------------------------------------------------------

namespace
{
/** Only one text can be edited at a time. */
struct EditSession
{
    ImGuiID id = 0;
    std::string buffer;
    bool focus = false;
    bool wasActive = false;
    bool modified = false;
    int lastFrame = 0;
};
EditSession g_edit;

/** The InputField being typed in. */
struct FieldSession
{
    ImGuiID id = 0;
    std::string buffer;
    bool modified = false;
    int lastFrame = 0;
};
FieldSession g_field;
int g_editEndedFrame = -1;

ImVec2 EditPadding() { return ImVec2(Ui(6.0f), Ui(3.0f)); }
} // namespace

bool IsEditingText()
{
    const int frame = ImGui::GetFrameCount();
    return (g_edit.id != 0 && frame <= g_edit.lastFrame + 1) ||
           (g_field.id != 0 && frame <= g_field.lastFrame + 1) ||
           g_editEndedFrame == frame;
}

EditEvent EditableText(const char *id, std::string &text,
                       const EditOptions &options)
{
    const ImGuiID key = ImGui::GetID(id);
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const ImVec2 pad = EditPadding();
    ImDrawList *dl = ImGui::GetWindowDrawList();

    // Forget an edit whose field has not been on screen.
    if (g_edit.id == key && ImGui::GetFrameCount() > g_edit.lastFrame + 1)
        g_edit.id = 0;

    if (g_edit.id != key)
    {
        const ImVec2 size(options.width, ImGui::GetTextLineHeight());
        bool clicked = false;
        if (options.enabled)
        {
            clicked = ImGui::InvisibleButton(id, size);
            if (ImGui::IsItemHovered())
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_TextInput);
                dl->AddRectFilled(ImVec2(pos.x - pad.x, pos.y - pad.y),
                                  ImVec2(pos.x + size.x + pad.x,
                                         pos.y + size.y + pad.y),
                                  U32(options.hoverColor), 4.0f);
            }
        }
        else
        {
            ImGui::Dummy(size);
        }

        const bool empty = text.empty();
        const std::string source = empty ? options.hint : text;
        const ImU32 color =
            U32(empty ? WithAlpha(options.color, options.color.w * 0.65f)
                      : options.color);
        const std::string fitted = FitText(source, options.width);
        dl->AddText(pos, color, fitted.c_str());
        if (fitted != source && options.enabled)
            TooltipIfHovered(text.c_str());

        if (clicked || options.begin)
        {
            g_edit = EditSession{};
            g_edit.id = key;
            g_edit.buffer = text;
            g_edit.focus = true;
            g_edit.lastFrame = ImGui::GetFrameCount();
        }
        return EditEvent::None;
    }

    g_edit.lastFrame = ImGui::GetFrameCount();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, pad);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushStyleColor(ImGuiCol_Border, Theme::Outline);
    ImGui::PushStyleColor(ImGuiCol_NavCursor, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, Theme::NotesBg);
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, Theme::NotesBg);
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, Theme::NotesBg);
    ImGui::SetCursorScreenPos(ImVec2(pos.x - pad.x, pos.y - pad.y));
    const float width = options.width + pad.x * 2.0f;
    if (g_edit.focus)
    {
        ImGui::SetKeyboardFocusHere();
        g_edit.focus = false;
    }
    ImGui::SetNextItemWidth(width);
    const bool changed =
        InputTextStd(id, g_edit.buffer, ImGuiInputTextFlags_AutoSelectAll);
    const bool active = ImGui::IsItemActive();
    ImGui::PopStyleColor(5);
    ImGui::PopStyleVar(2);

    if (!active && g_edit.wasActive)
    {
        const bool modified = g_edit.modified || changed;
        const bool cancelled = ImGui::IsKeyPressed(ImGuiKey_Escape, false);
        g_edit.id = 0;
        g_editEndedFrame = ImGui::GetFrameCount();
        if (!modified)
            return EditEvent::None;
        if (cancelled)
            return EditEvent::Cancelled;
        text = g_edit.buffer;
        return EditEvent::Finished;
    }
    g_edit.wasActive = g_edit.wasActive || active;
    if (!changed)
        return EditEvent::None;
    g_edit.modified = true;
    text = g_edit.buffer;
    return EditEvent::Changed;
}

// -----------------------------------------------------------------------------
// Fields
// -----------------------------------------------------------------------------

namespace
{
struct FieldInput
{
    std::string *text;
    FieldKind kind;
    size_t maxBytes;
};

int FieldCallback(ImGuiInputTextCallbackData *data)
{
    const auto *input = static_cast<FieldInput *>(data->UserData);
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize)
    {
        input->text->resize(static_cast<size_t>(data->BufTextLen));
        data->Buf = input->text->data();
    }
    else if (data->EventFlag == ImGuiInputTextFlags_CallbackCharFilter)
    {
        return data->EventChar < '0' || data->EventChar > '9' ? 1 : 0;
    }
    else if (data->EventFlag == ImGuiInputTextFlags_CallbackEdit &&
             data->BufTextLen > static_cast<int>(input->maxBytes))
    {
        // Cut between characters, not inside one.
        int end = static_cast<int>(input->maxBytes);
        while (end > 0 && (static_cast<unsigned char>(data->Buf[end]) & 0xC0) == 0x80)
            end--;
        data->DeleteChars(end, data->BufTextLen - end);
    }
    return 0;
}
} // namespace

void DrawFieldBox(const char *id, ImVec2 size)
{
    const ImVec2 min = ImGui::GetCursorScreenPos();
    const ImVec2 max(min.x + size.x, min.y + size.y);
    const bool typing = ImGui::GetActiveID() == ImGui::GetID(id);
    ImDrawList *dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(min, max, U32(Theme::NotesBg), 4.0f);
    dl->AddRect(min, max, U32(typing ? Theme::Text : Theme::FieldBorder), 4.0f);
}

EditEvent InputField(const char *id, std::string &text, const ImVec2 &size,
                     FieldKind kind, size_t maxBytes, bool boxed)
{
    const ImGuiID key = ImGui::GetID(id);
    const int frame = ImGui::GetFrameCount();
    if (g_field.id == key && frame > g_field.lastFrame + 1)
        g_field = FieldSession{};

    // What is typed stays in the session: the stored text may be adjusted, and
    // it only changes at the end of the frame.
    const bool ours = g_field.id == key;
    std::string idle = text;
    std::string &buffer = ours ? g_field.buffer : idle;

    FieldInput input{&buffer, kind, maxBytes};
    ImGuiInputTextFlags flags = ImGuiInputTextFlags_CallbackResize;
    if (kind == FieldKind::Number)
        flags |= ImGuiInputTextFlags_CallbackCharFilter;
    if (maxBytes > 0)
        flags |= ImGuiInputTextFlags_CallbackEdit;

    const bool typing = ImGui::GetActiveID() == key;
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, boxed ? 1.0f : 0.0f);
    ImGui::PushStyleColor(ImGuiCol_Border,
                          typing ? Theme::Text : Theme::FieldBorder);
    ImGui::PushStyleColor(ImGuiCol_NavCursor, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, Theme::NotesBg);
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, Theme::NotesBg);
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, Theme::NotesBg);
    bool changed = false;
    if (kind == FieldKind::Multiline)
    {
        changed = ImGui::InputTextMultiline(
            id, buffer.data(), buffer.capacity() + 1, size,
            flags | ImGuiInputTextFlags_WordWrap, FieldCallback, &input);
    }
    else
    {
        const float padY = (size.y - ImGui::GetFontSize()) * 0.5f;
        // Numbers sit in the middle, between their buttons.
        const float padX =
            kind == FieldKind::Number
                ? (std::max)(2.0f, (size.x - ImGui::CalcTextSize(buffer.c_str()).x) *
                                       0.5f)
                : ImGui::GetStyle().FramePadding.x;
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(padX, padY));
        ImGui::SetNextItemWidth(size.x);
        changed = ImGui::InputText(id, buffer.data(), buffer.capacity() + 1,
                                   flags | ImGuiInputTextFlags_AutoSelectAll,
                                   FieldCallback, &input);
        ImGui::PopStyleVar();
    }
    // Ask before anything else becomes the last item.
    const bool ended = ImGui::IsItemDeactivated();
    const bool active = ImGui::IsItemActive();
    ImGui::PopStyleColor(5);
    ImGui::PopStyleVar();

    if (!ours && active && !ended)
    {
        g_field = FieldSession{key, buffer, false, frame};
        if (!changed)
            return EditEvent::None;
        g_field.modified = true;
        text = g_field.buffer;
        return EditEvent::Changed;
    }
    if (!ours)
        return EditEvent::None;

    g_field.lastFrame = frame;
    g_field.modified = g_field.modified || changed;
    if (!active)
    {
        const bool modified = g_field.modified;
        const std::string typed = buffer;
        g_field = FieldSession{};
        g_editEndedFrame = frame;
        if (!modified)
            return EditEvent::None;
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            return EditEvent::Cancelled;
        text = typed;
        return EditEvent::Finished;
    }
    if (!changed)
        return EditEvent::None;
    text = g_field.buffer;
    return EditEvent::Changed;
}

// -----------------------------------------------------------------------------
// List rows
// -----------------------------------------------------------------------------

ListRowState ListRow(const char *id, float width, float height,
                     const ImVec4 *fill)
{
    ListRowState row;
    row.min = ImGui::GetCursorScreenPos();
    row.width = width;
    row.height = height;
    const ImVec2 max(row.min.x + width, row.min.y + height);

    ImGui::SetNextItemAllowOverlap();
    row.clicked = ImGui::InvisibleButton(id, ImVec2(width, height));
    row.doubleClicked = ImGui::IsItemHovered() &&
                        ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
    // Stays true while a button on the row is pressed.
    row.hovered = ImGui::IsWindowHovered(
                      ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
                  ImGui::IsMouseHoveringRect(row.min, max) &&
                  !ImGui::GetDragDropPayload();

    ImDrawList *dl = ImGui::GetWindowDrawList();
    if (fill)
        dl->AddRectFilled(row.min, max, U32(*fill));
    else if (row.hovered)
        dl->AddRectFilled(row.min, max, U32(Theme::Hover));
    if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)
        dl->AddRect(ImVec2(row.min.x + 1.0f, row.min.y + 1.0f),
                    ImVec2(max.x - 1.0f, max.y - 1.0f), U32(Theme::Text));
    return row;
}

bool RowText(const ListRowState &row, float x, float width, const char *text,
             const ImVec4 &color, bool alignRight)
{
    const std::string fitted = FitText(text, width);
    if (alignRight)
        x += width - ImGui::CalcTextSize(fitted.c_str()).x;
    ImGui::GetWindowDrawList()->AddText(
        ImVec2(row.min.x + x,
               row.min.y + (row.height - ImGui::GetFontSize()) * 0.5f),
        U32(color), fitted.c_str());
    return fitted != text;
}
