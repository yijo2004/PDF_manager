#include "ui_theme.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "imgui.h"

// Respects the current style alpha (disabled state, fades).
static ImU32 U32(const ImVec4 &c) { return ImGui::GetColorU32(c); }

static ImVec4 WithAlpha(const ImVec4 &c, float a)
{
    return ImVec4(c.x, c.y, c.z, a);
}

void ApplyCustomTheme()
{
    ImGuiStyle &style = ImGui::GetStyle();
    ImGui::StyleColorsDark();

    style.WindowRounding = 0.0f;
    style.ChildRounding = 8.0f;
    style.FrameRounding = 6.0f;
    style.PopupRounding = 8.0f;
    style.GrabRounding = 6.0f;
    style.ScrollbarRounding = 6.0f;
    style.TabRounding = 6.0f;
    style.WindowPadding = ImVec2(12.0f, 10.0f);
    style.FramePadding = ImVec2(10.0f, 7.0f);
    style.ItemSpacing = ImVec2(8.0f, 8.0f);
    style.ItemInnerSpacing = ImVec2(6.0f, 4.0f);
    style.ScrollbarSize = 10.0f;
    style.WindowBorderSize = 0.0f;
    style.ChildBorderSize = 0.0f;
    style.PopupBorderSize = 1.0f;
    style.FrameBorderSize = 0.0f;
    style.SeparatorTextBorderSize = 1.0f;

    ImVec4 *c = style.Colors;
    c[ImGuiCol_Text] = Theme::Text;
    c[ImGuiCol_TextDisabled] = Theme::TextDim;
    c[ImGuiCol_WindowBg] = Theme::Window;
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = ImVec4(0.125f, 0.130f, 0.148f, 1.0f);
    c[ImGuiCol_Border] = Theme::Border;
    c[ImGuiCol_MenuBarBg] = Theme::Window;
    c[ImGuiCol_TitleBg] = Theme::Window;
    c[ImGuiCol_TitleBgActive] = Theme::Window;
    c[ImGuiCol_FrameBg] = ImVec4(0.133f, 0.139f, 0.157f, 1.0f);
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.165f, 0.173f, 0.196f, 1.0f);
    c[ImGuiCol_FrameBgActive] = ImVec4(0.190f, 0.200f, 0.228f, 1.0f);
    c[ImGuiCol_Button] = ImVec4(0.165f, 0.173f, 0.196f, 1.0f);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.215f, 0.226f, 0.256f, 1.0f);
    c[ImGuiCol_ButtonActive] = ImVec4(0.250f, 0.264f, 0.300f, 1.0f);
    c[ImGuiCol_Header] = WithAlpha(Theme::Accent, 0.22f);
    c[ImGuiCol_HeaderHovered] = ImVec4(1, 1, 1, 0.06f);
    c[ImGuiCol_HeaderActive] = WithAlpha(Theme::Accent, 0.34f);
    c[ImGuiCol_Separator] = Theme::Border;
    c[ImGuiCol_SeparatorHovered] = Theme::Accent;
    c[ImGuiCol_SeparatorActive] = Theme::Accent;
    c[ImGuiCol_CheckMark] = Theme::Accent;
    c[ImGuiCol_SliderGrab] = Theme::Accent;
    c[ImGuiCol_SliderGrabActive] = Theme::AccentHover;
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = ImVec4(1, 1, 1, 0.14f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(1, 1, 1, 0.24f);
    c[ImGuiCol_ScrollbarGrabActive] = ImVec4(1, 1, 1, 0.34f);
    c[ImGuiCol_Tab] = Theme::Panel;
    c[ImGuiCol_TabHovered] = ImVec4(0.215f, 0.226f, 0.256f, 1.0f);
    c[ImGuiCol_TextSelectedBg] = WithAlpha(Theme::Accent, 0.40f);
    c[ImGuiCol_NavCursor] = Theme::Accent;
    c[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, 0.55f);
    c[ImGuiCol_DragDropTarget] = Theme::Accent;
}

// -----------------------------------------------------------------------------
// Buttons
// -----------------------------------------------------------------------------

bool PrimaryButton(const char *label, const ImVec2 &size)
{
    ImGui::PushStyleColor(ImGuiCol_Button, Theme::Accent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Theme::AccentHover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, Theme::AccentActive);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
    bool clicked = ImGui::Button(label, size);
    ImGui::PopStyleColor(4);
    return clicked;
}

bool SecondaryButton(const char *label, const ImVec2 &size)
{
    return ImGui::Button(label, size);
}

bool SubtleButton(const char *label, const ImVec2 &size)
{
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
    bool clicked = ImGui::Button(label, size);
    ImGui::PopStyleColor();
    return clicked;
}

bool DangerButton(const char *label, const ImVec2 &size)
{
    ImGui::PushStyleColor(ImGuiCol_Button, WithAlpha(Theme::Danger, 0.20f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                          WithAlpha(Theme::Danger, 0.40f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,
                          WithAlpha(Theme::Danger, 0.60f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.78f, 0.78f, 1.0f));
    bool clicked = ImGui::Button(label, size);
    ImGui::PopStyleColor(4);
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
    const float s = size * 0.5f; // half extent
    const float t = (std::max)(1.5f, size * 0.09f);

    switch (icon)
    {
    case Icon::Prev:
    {
        const ImVec2 pts[3] = {ImVec2(c.x + s * 0.35f, c.y - s * 0.65f),
                               ImVec2(c.x - s * 0.30f, c.y),
                               ImVec2(c.x + s * 0.35f, c.y + s * 0.65f)};
        dl->AddPolyline(pts, 3, col, 0, t);
        break;
    }
    case Icon::Next:
    {
        const ImVec2 pts[3] = {ImVec2(c.x - s * 0.35f, c.y - s * 0.65f),
                               ImVec2(c.x + s * 0.30f, c.y),
                               ImVec2(c.x - s * 0.35f, c.y + s * 0.65f)};
        dl->AddPolyline(pts, 3, col, 0, t);
        break;
    }
    case Icon::Back:
    {
        dl->AddLine(ImVec2(c.x + s * 0.65f, c.y), ImVec2(c.x - s * 0.65f, c.y),
                    col, t);
        const ImVec2 pts[3] = {ImVec2(c.x - s * 0.05f, c.y - s * 0.6f),
                               ImVec2(c.x - s * 0.65f, c.y),
                               ImVec2(c.x - s * 0.05f, c.y + s * 0.6f)};
        dl->AddPolyline(pts, 3, col, 0, t);
        break;
    }
    case Icon::Plus:
        dl->AddLine(ImVec2(c.x - s * 0.6f, c.y), ImVec2(c.x + s * 0.6f, c.y),
                    col, t);
        dl->AddLine(ImVec2(c.x, c.y - s * 0.6f), ImVec2(c.x, c.y + s * 0.6f),
                    col, t);
        break;
    case Icon::Minus:
        dl->AddLine(ImVec2(c.x - s * 0.6f, c.y), ImVec2(c.x + s * 0.6f, c.y),
                    col, t);
        break;
    case Icon::Close:
        dl->AddLine(ImVec2(c.x - s * 0.5f, c.y - s * 0.5f),
                    ImVec2(c.x + s * 0.5f, c.y + s * 0.5f), col, t);
        dl->AddLine(ImVec2(c.x - s * 0.5f, c.y + s * 0.5f),
                    ImVec2(c.x + s * 0.5f, c.y - s * 0.5f), col, t);
        break;
    case Icon::Play:
        dl->AddTriangleFilled(ImVec2(c.x - s * 0.40f, c.y - s * 0.62f),
                              ImVec2(c.x - s * 0.40f, c.y + s * 0.62f),
                              ImVec2(c.x + s * 0.65f, c.y), col);
        break;
    case Icon::Stop:
        dl->AddRectFilled(ImVec2(c.x - s * 0.5f, c.y - s * 0.5f),
                          ImVec2(c.x + s * 0.5f, c.y + s * 0.5f), col, 2.0f);
        break;
    case Icon::Sidebar:
    case Icon::Inspector:
    {
        ImVec2 a(c.x - s * 0.8f, c.y - s * 0.65f);
        ImVec2 b(c.x + s * 0.8f, c.y + s * 0.65f);
        dl->AddRect(a, b, col, 3.0f, 0, t);
        float lx = icon == Icon::Sidebar ? c.x - s * 0.25f : c.x + s * 0.25f;
        dl->AddLine(ImVec2(lx, a.y), ImVec2(lx, b.y), col, t);
        break;
    }
    case Icon::Search:
        dl->AddCircle(ImVec2(c.x - s * 0.12f, c.y - s * 0.12f), s * 0.55f, col,
                      0, t);
        dl->AddLine(ImVec2(c.x + s * 0.28f, c.y + s * 0.28f),
                    ImVec2(c.x + s * 0.72f, c.y + s * 0.72f), col, t);
        break;
    case Icon::Grip:
        for (int col_i = 0; col_i < 2; col_i++)
            for (int row = 0; row < 3; row++)
                dl->AddCircleFilled(
                    ImVec2(c.x + (col_i - 0.5f) * s * 0.55f,
                           c.y + (row - 1.0f) * s * 0.55f),
                    (std::max)(1.0f, size * 0.065f), col);
        break;
    case Icon::Perform:
    {
        const float e = s * 0.75f, l = s * 0.4f;
        // Four corner brackets (fullscreen glyph)
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sy = -1; sy <= 1; sy += 2)
            {
                ImVec2 p(c.x + sx * e, c.y + sy * e);
                dl->AddLine(p, ImVec2(p.x - sx * l, p.y), col, t);
                dl->AddLine(p, ImVec2(p.x, p.y - sy * l), col, t);
            }
        break;
    }
    case Icon::Refresh:
        dl->PathArcTo(c, s * 0.62f, -0.4f, 4.6f);
        dl->PathStroke(col, 0, t);
        dl->AddTriangleFilled(ImVec2(c.x + s * 0.62f, c.y - s * 0.62f),
                              ImVec2(c.x + s * 0.95f, c.y - s * 0.05f),
                              ImVec2(c.x + s * 0.15f, c.y - s * 0.15f), col);
        break;
    case Icon::Folder:
    {
        ImVec2 a(c.x - s * 0.8f, c.y - s * 0.5f);
        ImVec2 b(c.x + s * 0.8f, c.y + s * 0.6f);
        dl->AddRect(a, b, col, 3.0f, 0, t);
        dl->AddLine(ImVec2(a.x, c.y - s * 0.15f),
                    ImVec2(b.x, c.y - s * 0.15f), col, t);
        break;
    }
    case Icon::FitPage:
        dl->AddRect(ImVec2(c.x - s * 0.5f, c.y - s * 0.75f),
                    ImVec2(c.x + s * 0.5f, c.y + s * 0.75f), col, 2.0f, 0, t);
        break;
    case Icon::FitWidth:
        dl->AddLine(ImVec2(c.x - s * 0.8f, c.y - s * 0.7f),
                    ImVec2(c.x - s * 0.8f, c.y + s * 0.7f), col, t);
        dl->AddLine(ImVec2(c.x + s * 0.8f, c.y - s * 0.7f),
                    ImVec2(c.x + s * 0.8f, c.y + s * 0.7f), col, t);
        dl->AddLine(ImVec2(c.x - s * 0.6f, c.y), ImVec2(c.x + s * 0.6f, c.y),
                    col, t);
        dl->AddTriangleFilled(ImVec2(c.x - s * 0.62f, c.y),
                              ImVec2(c.x - s * 0.25f, c.y - s * 0.28f),
                              ImVec2(c.x - s * 0.25f, c.y + s * 0.28f), col);
        dl->AddTriangleFilled(ImVec2(c.x + s * 0.62f, c.y),
                              ImVec2(c.x + s * 0.25f, c.y - s * 0.28f),
                              ImVec2(c.x + s * 0.25f, c.y + s * 0.28f), col);
        break;
    case Icon::Copy:
        dl->AddRect(ImVec2(c.x - s * 0.25f, c.y - s * 0.25f),
                    ImVec2(c.x + s * 0.7f, c.y + s * 0.7f), col, 2.0f, 0, t);
        dl->AddRect(ImVec2(c.x - s * 0.7f, c.y - s * 0.7f),
                    ImVec2(c.x + s * 0.25f, c.y + s * 0.25f), col, 2.0f, 0, t);
        break;
    }
}

bool IconButton(const char *id, Icon icon, const char *tooltip, bool active,
                float size)
{
    if (size <= 0.0f)
        size = ImGui::GetFrameHeight();

    ImVec2 pos = ImGui::GetCursorScreenPos();
    bool clicked = ImGui::InvisibleButton(id, ImVec2(size, size));
    bool hovered = ImGui::IsItemHovered();
    bool held = ImGui::IsItemActive();

    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImVec2 max(pos.x + size, pos.y + size);
    if (held)
        dl->AddRectFilled(pos, max, U32(ImVec4(1, 1, 1, 0.14f)), 7.0f);
    else if (hovered)
        dl->AddRectFilled(pos, max, U32(ImVec4(1, 1, 1, 0.08f)), 7.0f);
    else if (active)
        dl->AddRectFilled(pos, max, U32(WithAlpha(Theme::Accent, 0.22f)),
                          7.0f);

    ImVec4 tint = active ? Theme::AccentHover : Theme::Text;
    DrawIcon(dl, icon, ImVec2(pos.x + size * 0.5f, pos.y + size * 0.5f),
             size * 0.46f, U32(tint));
    TooltipIfHovered(tooltip);
    return clicked;
}

float IconLabelButtonWidth(const char *label)
{
    return ImGui::GetFrameHeight() * 0.5f + ImGui::CalcTextSize(label).x +
           ImGui::GetStyle().FramePadding.x * 2.0f + 8.0f;
}

bool IconLabelButton(const char *id, Icon icon, const char *label,
                     bool primary, float height)
{
    if (height <= 0.0f)
        height = ImGui::GetFrameHeight();
    const float width = IconLabelButtonWidth(label);

    ImVec2 pos = ImGui::GetCursorScreenPos();
    bool clicked = ImGui::InvisibleButton(id, ImVec2(width, height));
    bool hovered = ImGui::IsItemHovered();
    bool held = ImGui::IsItemActive();

    ImVec4 bg = primary ? Theme::Accent : ImVec4(0.165f, 0.173f, 0.196f, 1);
    if (held)
        bg = primary ? Theme::AccentActive : ImVec4(0.25f, 0.264f, 0.3f, 1);
    else if (hovered)
        bg = primary ? Theme::AccentHover : ImVec4(0.215f, 0.226f, 0.256f, 1);

    ImDrawList *dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), U32(bg),
                      ImGui::GetStyle().FrameRounding);

    ImU32 fg = U32(primary ? ImVec4(1, 1, 1, 1) : Theme::Text);
    const float pad = ImGui::GetStyle().FramePadding.x;
    DrawIcon(dl, icon,
             ImVec2(pos.x + pad + height * 0.25f, pos.y + height * 0.5f),
             height * 0.46f, fg);
    ImVec2 textSize = ImGui::CalcTextSize(label);
    dl->AddText(ImVec2(pos.x + pad + height * 0.5f + 8.0f,
                       pos.y + (height - textSize.y) * 0.5f),
                fg, label);
    return clicked;
}

// -----------------------------------------------------------------------------
// Widgets
// -----------------------------------------------------------------------------

float StatusBadgeWidth(const char *label)
{
    return ImGui::CalcTextSize(label).x + 16.0f;
}

void StatusBadge(const char *label, const ImVec4 &color)
{
    ImVec2 textSize = ImGui::CalcTextSize(label);
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImVec2 pad(8.0f, 2.0f);
    ImVec2 size(textSize.x + pad.x * 2.0f, textSize.y + pad.y * 2.0f);

    ImDrawList *dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y),
                      U32(WithAlpha(color, 0.18f)), size.y * 0.5f);
    dl->AddText(ImVec2(pos.x + pad.x, pos.y + pad.y), U32(color), label);
    ImGui::Dummy(size);
}

void SectionLabel(const char *text)
{
    ImGui::PushStyleColor(ImGuiCol_Text, Theme::TextDim);
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.82f);
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    ImGui::PopStyleColor();
}

bool SegmentedControl(const char *id, const char *const *labels, int count,
                      int *selected, float width)
{
    const float height = ImGui::GetFrameHeight();
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height),
                      U32(ImVec4(0.133f, 0.139f, 0.157f, 1)), 8.0f);

    const float segW = (width - 4.0f) / static_cast<float>(count);
    bool changed = false;
    ImGui::PushID(id);
    for (int i = 0; i < count; i++)
    {
        ImVec2 a(pos.x + 2.0f + segW * static_cast<float>(i), pos.y + 2.0f);
        ImVec2 b(a.x + segW, pos.y + height - 2.0f);
        ImGui::SetCursorScreenPos(a);
        ImGui::PushID(i);
        bool clicked = ImGui::InvisibleButton("##seg", ImVec2(segW, height - 4.0f));
        bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();
        if (clicked && *selected != i)
        {
            *selected = i;
            changed = true;
        }
        const bool isSel = *selected == i;
        if (isSel)
            dl->AddRectFilled(a, b, U32(ImVec4(0.225f, 0.236f, 0.268f, 1)),
                              6.0f);
        else if (hovered)
            dl->AddRectFilled(a, b, U32(ImVec4(1, 1, 1, 0.05f)), 6.0f);
        ImVec2 ts = ImGui::CalcTextSize(labels[i]);
        dl->AddText(ImVec2(a.x + (segW - ts.x) * 0.5f,
                           a.y + (b.y - a.y - ts.y) * 0.5f),
                    U32(isSel ? Theme::Text : Theme::TextDim), labels[i]);
    }
    ImGui::PopID();
    ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y));
    ImGui::Dummy(ImVec2(width, height));
    return changed;
}

bool SearchField(const char *id, const char *hint, char *buf, size_t bufSize,
                 float width)
{
    ImVec2 pos = ImGui::GetCursorScreenPos();
    const float iconPad = ImGui::GetFrameHeight() * 0.8f;
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                        ImVec2(iconPad + 6.0f,
                               ImGui::GetStyle().FramePadding.y));
    ImGui::SetNextItemWidth(width);
    bool changed = ImGui::InputTextWithHint(id, hint, buf, bufSize);
    ImGui::PopStyleVar();
    DrawIcon(ImGui::GetWindowDrawList(), Icon::Search,
             ImVec2(pos.x + iconPad * 0.6f + 4.0f,
                    pos.y + ImGui::GetFrameHeight() * 0.5f),
             ImGui::GetFrameHeight() * 0.42f, U32(Theme::TextDim));
    return changed;
}

void TextClipped(ImDrawList *dl, ImVec2 pos, float maxWidth, ImU32 color,
                 const char *text)
{
    dl->PushClipRect(pos, ImVec2(pos.x + (std::max)(0.0f, maxWidth),
                                 pos.y + ImGui::GetTextLineHeight() + 4.0f),
                     true);
    dl->AddText(pos, color, text);
    dl->PopClipRect();
}

void PushTitleFont(float scale)
{
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * scale);
}

void PopTitleFont() { ImGui::PopFont(); }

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

bool InputTextStd(const char *label, std::string &value,
                  ImGuiInputTextFlags flags)
{
    flags |= ImGuiInputTextFlags_CallbackResize;
    return ImGui::InputText(label, value.data(), value.capacity() + 1, flags,
                            StdStringResizeCallback, &value);
}

bool InputTextMultilineStd(const char *label, std::string &value,
                           const ImVec2 &size, ImGuiInputTextFlags flags)
{
    flags |= ImGuiInputTextFlags_CallbackResize;
    return ImGui::InputTextMultiline(label, value.data(),
                                     value.capacity() + 1, size, flags,
                                     StdStringResizeCallback, &value);
}
