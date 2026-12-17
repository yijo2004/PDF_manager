#pragma once

#include <string>

#include "imgui.h"

namespace Theme
{
inline const ImVec4 Accent(0.357f, 0.553f, 0.937f, 1.0f);     // #5B8DEF
inline const ImVec4 AccentHover(0.447f, 0.620f, 0.965f, 1.0f);
inline const ImVec4 AccentActive(0.290f, 0.470f, 0.850f, 1.0f);
inline const ImVec4 Live(0.298f, 0.765f, 0.541f, 1.0f);       // #4CC38A
inline const ImVec4 Danger(0.898f, 0.282f, 0.302f, 1.0f);     // #E5484D
inline const ImVec4 Text(0.900f, 0.910f, 0.930f, 1.0f);
inline const ImVec4 TextDim(0.560f, 0.580f, 0.630f, 1.0f);
inline const ImVec4 Panel(0.110f, 0.114f, 0.129f, 1.0f);      // #1C1D21
inline const ImVec4 Window(0.086f, 0.090f, 0.102f, 1.0f);     // #16171A
inline const ImVec4 Canvas(0.059f, 0.063f, 0.071f, 1.0f);     // #0F1012
inline const ImVec4 Border(0.165f, 0.173f, 0.192f, 1.0f);     // #2A2C31
} // namespace Theme

enum class Icon
{
    Prev,
    Next,
    Down,
    Plus,
    Close,
    Play,
    Stop,
    Sidebar,
    Search,
    Grip,
    Perform,
    Back,
    Folder,
    More
};

void ApplyCustomTheme();

// Buttons
bool PrimaryButton(const char *label, const ImVec2 &size = ImVec2(0, 0));
bool SecondaryButton(const char *label, const ImVec2 &size = ImVec2(0, 0));
bool DangerButton(const char *label, const ImVec2 &size = ImVec2(0, 0));

/** Square, frameless icon button drawn with vector shapes. */
bool IconButton(const char *id, Icon icon, const char *tooltip = nullptr,
                bool active = false, float size = 0.0f);
/** Button with an icon followed by a label. */
bool IconLabelButton(const char *id, Icon icon, const char *label,
                     bool primary, float height = 0.0f);
float IconLabelButtonWidth(const char *label);
/** Button with a label and a small down-caret (opens a menu). */
bool DropdownButton(const char *id, const char *label, float width,
                    float height = 0.0f);

void DrawIcon(ImDrawList *drawList, Icon icon, ImVec2 center, float size,
              ImU32 color);

// Small widgets
void StatusBadge(const char *label, const ImVec4 &color);
float StatusBadgeWidth(const char *label);
void SectionLabel(const char *text);
bool SegmentedControl(const char *id, const char *const *labels, int count,
                      int *selected, float width);
bool SearchField(const char *id, const char *hint, char *buf, size_t bufSize,
                 float width);
void TooltipIfHovered(const char *text);
void TextClipped(ImDrawList *drawList, ImVec2 pos, float maxWidth,
                 ImU32 color, const char *text);

/** Title-sized text (larger than body, same font). */
void PushTitleFont(float scale = 1.25f);
void PopTitleFont();

bool InputTextStd(const char *label, std::string &value,
                  ImGuiInputTextFlags flags = 0);
bool InputTextMultilineStd(const char *label, std::string &value,
                           const ImVec2 &size, ImGuiInputTextFlags flags = 0);
