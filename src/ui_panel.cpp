#include <algorithm>
#include <string>
#include <utility>

#include "imgui.h"
#include "pdf_library.h"
#include "pdf_viewer.h"
#include "setlist_gen.h"
#include "setlist_history.h"
#include "ui_actions.h"
#include "ui_app.h"
#include "ui_theme.h"

float PanelPadding() { return Ui(24.0f); }

float RowHeight() { return Ui(44.0f); }

std::string CountText(size_t count, const char *noun)
{
    return std::to_string(count) + " " + noun + (count == 1 ? "" : "s");
}

SongColumns SetlistColumns(float rowW, float nameX, bool hasNotes)
{
    SongColumns c;
    c.name = nameX;
    c.key = rowW - Ui(98.0f);
    c.keyW = Ui(38.0f);
    c.note = c.key - Ui(20.0f);
    c.nameW = c.key - c.name - Ui(hasNotes ? 38.0f : 16.0f);
    c.tempoW = Ui(34.0f);
    c.tempo = rowW - PanelPadding() - c.tempoW;
    return c;
}

void DragSource(const char *type, int index, const std::string &name)
{
    if (IsEditingText() || !ImGui::BeginDragDropSource())
        return;
    ImGui::SetDragDropPayload(type, &index, sizeof(index));
    ImGui::TextUnformatted(name.c_str());
    ImGui::EndDragDropSource();
}

// =============================================================================
// Menus
// =============================================================================

static void ClearSongs(AppContext &ctx, int index)
{
    const Setlist *setlist = ctx.setlists.GetSetlist(static_cast<size_t>(index));
    if (!setlist)
        return;
    const std::string label = "Cleared " + setlist->GetName();
    const SetlistItem *active = ctx.setlists.GetActiveItem();
    ctx.ui.removedCurrentId =
        active && ctx.setlists.GetActiveSetlistIndex() == index ? active->id : 0;
    ctx.setlists.ClearSetlist(static_cast<size_t>(index));
    CommitEdit(ctx, label, true);
}

void DrawSetlistActions(AppContext &ctx, int index)
{
    const Setlist *setlist = ctx.setlists.GetSetlist(static_cast<size_t>(index));
    if (!setlist)
        return;

    if (ImGui::MenuItem("Rename"))
        ctx.ui.renameId = setlist->GetId();
    if (ImGui::MenuItem("Duplicate"))
        Later([&ctx, index] { DuplicateSetlist(ctx, index); });
    if (ImGui::BeginMenu("Move to folder"))
    {
        const auto move = [&](const std::string &folder) {
            Later([&ctx, index, folder] {
                if (ctx.setlists.MoveSetlistToFolder(static_cast<size_t>(index),
                                                     folder))
                    CommitEdit(ctx, "Move setlist");
            });
        };
        const std::string &current = setlist->GetFolder();
        if (ImGui::MenuItem("No folder", nullptr, current.empty()) &&
            !current.empty())
            move("");
        const auto &folders = ctx.setlists.GetFolders();
        for (size_t i = 0; i < folders.size(); i++)
        {
            ImGui::PushID(static_cast<int>(i));
            const bool here = folders[i].name == current;
            if (ImGui::MenuItem(folders[i].name.c_str(), nullptr, here) && !here)
                move(folders[i].name);
            ImGui::PopID();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("New folder"))
            Later([&ctx, index] { CreateFolderAndRename(ctx, index); });
        ImGui::EndMenu();
    }
    if (ImGui::MenuItem("Remove all songs", nullptr, false,
                        setlist->GetItemCount() > 0))
        Later([&ctx, index] { ClearSongs(ctx, index); });
    ImGui::PushStyleColor(ImGuiCol_Text, Theme::Danger);
    if (ImGui::MenuItem("Delete setlist"))
        Later([&ctx, index] { DeleteSetlist(ctx, index); });
    ImGui::PopStyleColor();
}

/** New setlists go in the folder on screen. */
static std::string NewSetlistFolder(const AppUiState &ui)
{
    return ui.panelView == PanelView::Home ? ui.homeFolder : "";
}

void DrawAppMenu(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    const bool hasDoc = ctx.viewer.IsLoaded();

    int index = -1;
    if (ui.panelView == PanelView::Setlist && OpenedSetlist(ctx, &index))
    {
        DrawSetlistActions(ctx, index);
        ImGui::Separator();
    }
    if (ImGui::MenuItem("New setlist"))
        Later([&ctx, folder = NewSetlistFolder(ui)] {
            CreateSetlistAndOpen(ctx, folder);
        });
    if (ImGui::MenuItem("New folder"))
        Later([&ctx] { CreateFolderAndRename(ctx); });
    if (ImGui::MenuItem("Undo", SC("Z"), false, ctx.history.CanUndo()))
        Later([&ctx] { UndoEdit(ctx); });
    if (ImGui::MenuItem("Redo", SC("Shift+Z"), false, ctx.history.CanRedo()))
        Later([&ctx] { RedoEdit(ctx); });
    if (ImGui::MenuItem("Save setlists", SC("S")))
        SaveSetlistsNow(ctx);
    ImGui::Separator();
    if (ImGui::MenuItem("Choose charts folder", SC("O")))
        Later([&ctx] { OpenLibraryFolder(ctx); });
    if (ImGui::MenuItem("Refresh songs", nullptr, false, ctx.library.IsLoaded()))
        Later([&ctx] { RefreshLibrary(ctx); });
    if (ImGui::MenuItem("Close chart", nullptr, false, hasDoc))
        Later([&ctx] { CloseDocument(ctx); });
    ImGui::Separator();
    if (ImGui::MenuItem("Perform", "F5", false,
                        ui.panelView != PanelView::Home && (hasDoc || index >= 0)))
        Later([&ctx] { EnterPerformMode(ctx); });
    if (ImGui::MenuItem("Show this panel", SC("B"), ui.panelVisible))
        Later([&ctx] { TogglePanel(ctx); });
    ImGui::MenuItem("Show song details", SC("I"), &ui.showDetails);
    ImGui::MenuItem("Show page thumbnails", nullptr, &ui.showPageStrip, hasDoc);
    ImGui::Separator();
    if (ImGui::MenuItem("Preferences", SC(",")))
        ui.settingsOpen = true;
}

// =============================================================================
// Panel
// =============================================================================

bool MoreButton(const char *id, const char *tooltip)
{
    return IconButton(id, Icon::More, tooltip, false, Ui(32.0f));
}

void DrawBackLink(AppContext &ctx, const std::string &text, Icon icon)
{
    const ImVec2 window = ImGui::GetWindowPos();
    const float pad = PanelPadding();
    const float h = Ui(28.0f);
    PushText(TextStyle::Secondary);
    const float textX = Ui(icon == Icon::None ? 23.0f : 48.0f);
    const float maxW = ImGui::GetWindowWidth() - pad * 2.0f - textX - Ui(40.0f);
    const std::string fitted = FitText(text, maxW);
    const ImVec2 min(window.x + pad, window.y + Ui(14.0f));
    ImGui::SetCursorScreenPos(min);
    if (ImGui::InvisibleButton(
            "##back", ImVec2(textX + ImGui::CalcTextSize(fitted.c_str()).x, h)))
        Later([&ctx] { ShowHome(ctx); });
    const ImU32 color = ImGui::GetColorU32(
        ImGui::IsItemHovered() ? Theme::Text : Theme::TextDim);
    TooltipIfHovered("Back to setlists");
    ImDrawList *dl = ImGui::GetWindowDrawList();
    DrawIcon(dl, Icon::Prev, ImVec2(min.x + Ui(8.0f), min.y + h * 0.5f),
             Ui(16.0f), color);
    DrawIcon(dl, icon, ImVec2(min.x + Ui(32.0f), min.y + h * 0.5f), Ui(17.0f),
             color);
    dl->AddText(
        ImVec2(min.x + textX, min.y + (h - ImGui::GetFontSize()) * 0.5f), color,
        fitted.c_str());
    PopText();
}

bool DrawSaveStatus(AppContext &ctx, float width)
{
    const AppUiState &ui = ctx.ui;
    const bool unsaved = ui.setlistsDirty && !ui.autoSaveSetlists;
    if (!ui.saveFailed && !unsaved)
        return false;

    const char *action = ui.saveFailed ? "Try again" : "Save";
    const float actionW = ImGui::CalcTextSize(action).x + 12.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    TextClipped(
        ImGui::GetWindowDrawList(),
        ImVec2(pos.x, pos.y + ImGui::GetStyle().FramePadding.y),
        width - actionW - Ui(8.0f),
        ImGui::GetColorU32(ui.saveFailed ? Theme::Danger : Theme::TextDim),
        ui.saveFailed ? "Setlists can't be saved" : "Unsaved changes");
    ImGui::SetCursorScreenPos(ImVec2(pos.x + width - actionW + 6.0f, pos.y));
    if (TextButton(action, Theme::Text))
        SaveSetlistsNow(ctx);
    return true;
}

static bool UndoMessageVisible(const AppUiState &ui)
{
    return !ui.undoMessage.empty() && ImGui::GetTime() < ui.undoMessageUntil;
}

static void DrawFooter(AppContext &ctx, float width)
{
    AppUiState &ui = ctx.ui;
    const float pad = PanelPadding();
    const float inner = width - pad * 2.0f;
    const float left = ImGui::GetWindowPos().x + pad;
    const float buttonH = Ui(40.0f);

    if (UndoMessageVisible(ui))
    {
        const ImVec2 pos(left, ImGui::GetCursorScreenPos().y);
        const float undoW = ImGui::CalcTextSize("Undo").x + 12.0f;
        TextClipped(ImGui::GetWindowDrawList(),
                    ImVec2(pos.x, pos.y + ImGui::GetStyle().FramePadding.y),
                    inner - undoW - Ui(8.0f), ImGui::GetColorU32(Theme::Text),
                    ui.undoMessage.c_str());
        ImGui::SetCursorScreenPos(ImVec2(pos.x + inner - undoW + 6.0f, pos.y));
        PushText(TextStyle::Strong);
        if (TextButton("Undo##message", Theme::Text))
            Later([&ctx] { UndoEdit(ctx); });
        PopText();
    }
    ImGui::SetCursorScreenPos(ImVec2(left, ImGui::GetCursorScreenPos().y));
    DrawSaveStatus(ctx, inner);

    // The setlists screen has its buttons where they apply.
    if (ui.panelView == PanelView::Home)
        return;
    ImGui::SetCursorPos(
        ImVec2(pad, ImGui::GetWindowHeight() - Ui(20.0f) - buttonH));

    // The main action fills the width that the second one leaves.
    const auto twoButtons = [&](const char *main, bool mainOn, const char *second,
                                Icon secondIcon) {
        const float gap = Ui(10.0f);
        const float secondW =
            (std::min)(ButtonWidth(second, secondIcon), inner * 0.55f);
        ImGui::BeginDisabled(!mainOn);
        const bool first =
            PrimaryButton(main, ImVec2(inner - secondW - gap, buttonH));
        ImGui::EndDisabled();
        ImGui::SameLine(0.0f, gap);
        const bool other =
            SecondaryButton(second, ImVec2(secondW, buttonH), secondIcon);
        return first ? 1 : other ? 2 : 0;
    };

    if (ui.addSongsOpen)
    {
        if (PrimaryButton("Done", ImVec2(inner, buttonH)))
            Later([&ctx] { CloseAddSongs(ctx); });
    }
    else if (ui.panelView == PanelView::Setlist)
    {
        const Setlist *setlist = OpenedSetlist(ctx);
        const int pressed =
            twoButtons("Perform", setlist && setlist->GetItemCount() > 0,
                       "Add songs", Icon::Plus);
        if (pressed == 1)
            Later([&ctx] { EnterPerformMode(ctx); });
        else if (pressed == 2)
            Later([&ctx] { OpenAddSongs(ctx); });
    }
    else
    {
        ImGui::BeginDisabled(!ctx.viewer.IsLoaded());
        if (PrimaryButton("Perform", ImVec2(inner, buttonH)))
            Later([&ctx] { EnterPerformMode(ctx); });
        ImGui::EndDisabled();
    }
}

void RenderPanel(AppContext &ctx, const Layout &l)
{
    AppUiState &ui = ctx.ui;
    int index = -1;
    const Setlist *setlist = OpenedSetlist(ctx, &index);
    // The setlist may have disappeared through undo.
    if (ui.panelView == PanelView::Setlist && !setlist)
        ShowHome(ctx);
    if (l.panelW <= 0.0f)
        return;

    ImGui::SetNextWindowPos(l.origin);
    ImGui::SetNextWindowSize(ImVec2(l.panelW, l.size.y));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##Panel", nullptr, kPaneFlags);
    ImGui::PopStyleVar();

    const float line = ImGui::GetFrameHeightWithSpacing();
    float footerH = Ui(ui.panelView == PanelView::Home ? 12.0f : 76.0f);
    if (UndoMessageVisible(ui))
        footerH += line;
    if (ui.saveFailed || (ui.setlistsDirty && !ui.autoSaveSetlists))
        footerH += line;

    switch (ui.panelView)
    {
    case PanelView::Home:
        DrawFolders(ctx, footerH);
        break;
    case PanelView::Setlist:
        DrawSetlistView(ctx, *setlist, index, footerH);
        break;
    case PanelView::AllSongs:
        DrawSongList(ctx, SongListMode::Browse, footerH);
        break;
    }

    ImGui::SetCursorPos(ImVec2(0.0f, l.size.y - footerH + Ui(8.0f)));
    DrawFooter(ctx, l.panelW);

    const float size = Ui(32.0f);
    ImGui::SetCursorPos(
        ImVec2(l.panelW - PanelPadding() - size + Ui(6.0f),
               Ui(ui.panelView == PanelView::Home ? 19.0f : 12.0f)));
    if (MoreButton("##menu", "Menu"))
        ImGui::OpenPopup("##appMenu");
    const ImVec2 corner(ImGui::GetItemRectMin().x,
                        ImGui::GetItemRectMax().y + 4.0f);
    ImGui::SetNextWindowPos(corner);
    if (ImGui::BeginPopup("##appMenu"))
    {
        DrawAppMenu(ctx);
        ImGui::EndPopup();
    }
    ImGui::End();
}
