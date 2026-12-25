#pragma once

#include <string>

#include "imgui.h"

struct ImFont;

namespace Theme
{
constexpr ImVec4 Rgb(unsigned int hex)
{
    return ImVec4(static_cast<float>((hex >> 16) & 0xFF) / 255.0f,
                  static_cast<float>((hex >> 8) & 0xFF) / 255.0f,
                  static_cast<float>(hex & 0xFF) / 255.0f, 1.0f);
}

// Neutral greys, from the back to the front. Each has one job, so parts of the
// app that do the same thing always match.
/** Behind the pages and the list of setlists */
inline constexpr ImVec4 Canvas = Rgb(0x101010);
/** Every panel and bar */
inline constexpr ImVec4 Panel = Rgb(0x1B1B1B);
/** What opens over or beside those: menus, dialogs, Add songs */
inline constexpr ImVec4 Raised = Rgb(0x252525);
inline constexpr ImVec4 Hover = Rgb(0x303030);
/** Inside text fields and checkboxes */
inline constexpr ImVec4 Field = Rgb(0x121212);

/** Lines between panels and between rows */
inline constexpr ImVec4 Divider = Rgb(0x343434);
inline constexpr ImVec4 FieldBorder = Rgb(0x5C5C5C);
/** Buttons */
inline constexpr ImVec4 Outline = Rgb(0x757575);

inline constexpr ImVec4 Text = Rgb(0xEDEDED);
inline constexpr ImVec4 TextDim = Rgb(0xA6A6A6);

/** The only accent. Only ever marks the current song. */
inline constexpr ImVec4 Current = Rgb(0xE8BC3A);
inline constexpr ImVec4 OnCurrent = Rgb(0x1B1B1B);
inline constexpr ImVec4 Danger = Rgb(0xF0908A);
} // namespace Theme

enum class TextStyle
{
    Body,
    Secondary,
    PanelTitle,
    SetlistName,
    Strong,
    RowTitle,
    Bar, // Perform mode's bar
    BarStrong
};

enum class Icon
{
    None,
    Prev,
    Next,
    Down,
    Panel,
    Details,
    Thumbnails,
    Folder,
    List,
    Note,
    Plus,
    Minus,
    Search,
    Grip,
    More
};

void ApplyCustomTheme();

/** Scale a size from the mockups (drawn for the 24 px font) to the font used. */
float Ui(float size);

void SetAppFonts(ImFont *regular, ImFont *semibold);
void PushText(TextStyle style);
void PopText();

// Buttons
bool PrimaryButton(const char *label, const ImVec2 &size = ImVec2(0, 0),
                   Icon icon = Icon::None);
bool SecondaryButton(const char *label, const ImVec2 &size = ImVec2(0, 0),
                     Icon icon = Icon::None);
/** Width that fits the label, its icon and some space around them. */
float ButtonWidth(const char *label, Icon icon = Icon::None);
bool DangerButton(const char *label, const ImVec2 &size = ImVec2(0, 0));

/** Square, frameless icon button drawn with vector shapes. */
bool IconButton(const char *id, Icon icon, const char *tooltip = nullptr,
                bool active = false, float size = 0.0f);
/** Frameless button for quiet actions. */
bool TextButton(const char *label, const ImVec4 &color = Theme::TextDim);

void DrawIcon(ImDrawList *drawList, Icon icon, ImVec2 center, float size,
              ImU32 color);

// Small widgets
void SearchField(const char *id, const char *hint, char *buf, size_t bufSize,
                 float width);
void TooltipIfHovered(const char *text);
/** Shorten to fit, ending in "…". Never splits a character. */
std::string FitText(const std::string &text, float width);
/** Draw text shortened to maxWidth. Returns true if it was shortened. */
bool TextClipped(ImDrawList *drawList, ImVec2 pos, float maxWidth,
                 ImU32 color, const char *text);

void DrawCenteredText(ImDrawList *drawList, ImVec2 center, const char *text,
                      ImU32 color);

enum class EditEvent
{
    None,
    Changed,  // typing; the text holds what has been typed so far
    Finished, // done, with changes
    Cancelled // Esc; go back to the text from before
};

struct EditOptions
{
    float width = 0.0f;
    ImVec4 color = Theme::Text;
    /** Clicks start editing. If false, only `begin` does. */
    bool enabled = true;
    /** Start editing now. */
    bool begin = false;
};

/** True while a text is being edited, and in the frame that ended it. */
bool IsEditingText();
/** Plain text that turns into a field when clicked. */
EditEvent EditableText(const char *id, std::string &text,
                       const EditOptions &options);

enum class FieldKind
{
    Text,
    Number, // digits only
    Multiline
};
/**
 * A field with a visible box, always ready for typing. Reports the same events
 * as EditableText. maxBytes limits the length; 0 means no limit.
 */
EditEvent InputField(const char *id, std::string &text, const ImVec2 &size,
                     FieldKind kind = FieldKind::Text, size_t maxBytes = 0,
                     bool boxed = true);
/**
 * The box of a field that shares it with buttons. Draw it first, then the field
 * with this id and boxed = false.
 */
void DrawFieldBox(const char *id, ImVec2 size);

/** A full-width row in a list. Its button is the last item submitted. */
struct ListRowState
{
    ImVec2 min;
    float width = 0.0f;
    float height = 0.0f;
    bool clicked = false;
    bool doubleClicked = false;
    /** The pointer is over the row, including any fields on it. */
    bool hovered = false;

    float Bottom() const { return min.y + height; }
};
ListRowState ListRow(const char *id, float width, float height,
                     const ImVec4 *fill = nullptr);
/** Continue below the row, whatever was drawn on it. */
void EndRow(const ListRowState &row);
/** Menu for a right click on the row. If true, call ImGui::EndPopup(). */
bool BeginRowMenu(const ListRowState &row, const char *id);
/** Menu item for something that deletes. */
bool DangerMenuItem(const char *label, const char *shortcut = nullptr);
/** Vertically centered in the row, shortened to fit. True if shortened. */
bool RowText(const ListRowState &row, float x, float width, const char *text,
             const ImVec4 &color, bool alignRight = false);
