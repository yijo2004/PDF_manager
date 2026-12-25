#include "ui_app.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "imgui.h"
#include "imgui_internal.h"
#include "pdf_library.h"
#include "pdf_viewer.h"
#include "setlist_gen.h"
#include "ui_actions.h"
#include "ui_theme.h"

static std::vector<std::function<void()>> g_later;

void Later(std::function<void()> action) { g_later.push_back(std::move(action)); }

static void RunLater()
{
    std::vector<std::function<void()>> actions;
    actions.swap(g_later);
    for (const auto &action : actions)
        action();
}

bool PopupOpen()
{
    return ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId |
                                           ImGuiPopupFlags_AnyPopupLevel);
}

void HandleEdit(AppContext &ctx, EditEvent event, const char *label,
                std::function<void()> apply)
{
    if (event == EditEvent::None)
        return;
    Later([&ctx, event, label = std::string(label), apply = std::move(apply)] {
        if (event == EditEvent::Cancelled)
        {
            RevertTyping(ctx);
            return;
        }
        NoteTyping(ctx, label);
        apply();
        if (event == EditEvent::Finished)
            CommitTyping(ctx);
    });
}

static void HandleNameEdit(AppContext &ctx, EditEvent event, const char *label,
                           const std::string &name, std::function<void()> apply)
{
    // An empty name is never stored; leaving it empty brings the old one back.
    if (event == EditEvent::Finished && name.empty())
        Later([&ctx] { RevertTyping(ctx); });
    else if (event == EditEvent::Cancelled || !name.empty())
        HandleEdit(ctx, event, label, std::move(apply));
}

void HandleSetlistRename(AppContext &ctx, EditEvent event, int index,
                         const std::string &name)
{
    HandleNameEdit(ctx, event, "Rename setlist", name, [&ctx, index, name] {
        ctx.setlists.GetSetlist(static_cast<size_t>(index))->SetName(name);
    });
}

void HandleSongRename(AppContext &ctx, EditEvent event, int setlistIndex,
                      int itemIndex, const std::string &name)
{
    HandleNameEdit(ctx, event, "Rename song", name,
                   [&ctx, setlistIndex, itemIndex, name] {
                       ctx.setlists.GetSetlist(static_cast<size_t>(setlistIndex))
                           ->GetItemsMut()[static_cast<size_t>(itemIndex)]
                           .name = name;
                   });
}

void BeginPane(const char *id, ImVec2 pos, ImVec2 size, const ImVec4 &background,
               ImGuiWindowFlags flags)
{
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, background);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin(id, nullptr, flags);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

// =============================================================================
// Layout
// =============================================================================

static Layout ComputeLayout(const AppContext &ctx, const ImGuiViewport *viewport)
{
    const AppUiState &ui = ctx.ui;
    Layout l;
    l.origin = viewport->WorkPos;
    l.size = viewport->WorkSize;

    // Before a folder is chosen, the only thing to show is that choice.
    l.firstRun = !ctx.library.IsLoaded() && !ctx.viewer.IsLoaded() &&
                 ctx.setlists.GetSetlistCount() == 0;
    if (ui.panelVisible && !l.firstRun)
        l.panelW = std::clamp(l.size.x * ui.panelWidthRatio, Ui(300.0f),
                              (std::max)(Ui(300.0f), l.size.x * 0.45f));

    const float minPage = Ui(280.0f);
    const bool home = ui.panelView == PanelView::Home;
    if (!l.firstRun && !home && (ctx.viewer.IsLoaded() || !ui.panelVisible))
        l.barH = Ui(56.0f);
    const bool addSongs = ui.addSongsOpen && l.panelW > 0.0f;
    if (addSongs)
    {
        // In a narrow window, Add songs takes the place of the page.
        const float rest = l.size.x - l.panelW;
        l.addSongsW = Ui(440.0f);
        if (rest - l.addSongsW < minPage)
            l.addSongsW = rest;
    }
    // Details belong to the current song, not to a chart being looked at.
    if (ui.panelView == PanelView::Setlist && !addSongs && !ui.previewing &&
        ctx.setlists.IsActive())
    {
        const float detailsW = Ui(320.0f);
        l.detailsFit = l.CanvasW() - detailsW >= minPage;
        if (ui.showDetails && l.detailsFit)
            l.detailsW = detailsW;
    }
    const float stripW = Ui(130.0f);
    if (!home && ui.showPageStrip && ctx.viewer.IsLoaded() &&
        l.CanvasW() - stripW >= minPage)
        l.stripW = stripW;

    // Windows start on whole pixels; anything else leaves gaps between them.
    for (float *length : {&l.panelW, &l.addSongsW, &l.stripW, &l.detailsW, &l.barH})
        *length = std::floor(*length);
    return l;
}

/** Drag the edge between the panel and the rest. */
static void HandlePanelEdge(AppUiState &ui, const Layout &l)
{
    static bool dragging = false;
    if (l.panelW <= 0.0f)
    {
        dragging = false;
        return;
    }
    const ImGuiIO &io = ImGui::GetIO();
    const float x = l.origin.x + l.panelW;
    const bool hovered = !PopupOpen() && !ImGui::GetDragDropPayload() &&
                         io.MousePos.x >= x - 4.0f && io.MousePos.x <= x + 4.0f &&
                         io.MousePos.y >= l.origin.y &&
                         io.MousePos.y <= l.origin.y + l.size.y;
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        dragging = true;
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
        dragging = false;
    if (!hovered && !dragging)
        return;

    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    ImGui::GetForegroundDrawList()->AddRectFilled(
        ImVec2(x - 1.0f, l.origin.y), ImVec2(x + 1.0f, l.origin.y + l.size.y),
        ImGui::GetColorU32(Theme::Outline));
    if (dragging)
        ui.panelWidthRatio =
            std::clamp((io.MousePos.x - l.origin.x) / l.size.x, 0.16f, 0.45f);
}

// =============================================================================
// Keyboard shortcuts
// =============================================================================

static void RemoveFocusedSong(AppContext &ctx)
{
    const AppUiState &ui = ctx.ui;
    int index = -1;
    const Setlist *setlist = OpenedSetlist(ctx, &index);
    if (!setlist || !ui.panelVisible || ui.panelView != PanelView::Setlist)
        return;
    // Does nothing when the song isn't in this setlist.
    RemoveSong(ctx, index, setlist->FindItemById(ui.focusedItemId));
}

static void HandleGlobalShortcuts(AppContext &ctx)
{
    ImGuiIO &io = ImGui::GetIO();
    AppUiState &ui = ctx.ui;

    // Shortcuts with a command modifier work even while typing in a field.
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S))
        SaveSetlistsNow(ctx);
    if (ImGui::IsKeyPressed(ImGuiKey_F5, false) && !io.WantTextInput)
    {
        if (ui.performMode)
            ExitPerformMode(ctx);
        else
            EnterPerformMode(ctx);
    }

    if (io.WantTextInput || PopupOpen())
        return;

    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_O))
        OpenLibraryFolder(ctx);
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Comma))
        ui.settingsOpen = true;
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_B))
        TogglePanel(ctx);
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_I))
        ui.showDetails = !ui.showDetails;

    if (!ui.performMode)
    {
        // Undo repeats while held, like it does in a text field.
        if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Z,
                                     ImGuiInputFlags_Repeat))
            UndoEdit(ctx);
        if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift |
                                     ImGuiKey_Z) ||
            ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Y))
            RedoEdit(ctx);
        if (ImGui::IsKeyPressed(ImGuiKey_Delete, false) ||
            ImGui::IsKeyPressed(ImGuiKey_Backspace, false))
            RemoveFocusedSong(ctx);
    }

    // On the setlists screen a chart may be open, but it isn't visible.
    if (ctx.viewer.IsLoaded() &&
        (ui.performMode || ui.panelView != PanelView::Home))
    {
        if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Equal) ||
            ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_KeypadAdd))
            ctx.viewer.ZoomIn();
        if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Minus) ||
            ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_KeypadSubtract))
            ctx.viewer.ZoomOut();
        if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_0))
            ctx.viewer.ResetZoom();

        // Page turning. Pedals usually send PageUp/PageDown or arrows. Never
        // repeat in performance mode so a held pedal can't skip songs.
        const bool repeat = !ui.performMode;
        bool next = ImGui::IsKeyPressed(ImGuiKey_RightArrow, repeat) ||
                    ImGui::IsKeyPressed(ImGuiKey_PageDown, repeat);
        bool prev = ImGui::IsKeyPressed(ImGuiKey_LeftArrow, repeat) ||
                    ImGui::IsKeyPressed(ImGuiKey_PageUp, repeat);
        if (ui.performMode)
        {
            next = next || ImGui::IsKeyPressed(ImGuiKey_DownArrow, false) ||
                   ImGui::IsKeyPressed(ImGuiKey_Space, false);
            prev = prev || ImGui::IsKeyPressed(ImGuiKey_UpArrow, false);
        }
        // The same keys would also move the keyboard focus.
        if (next || prev)
            ImGui::NavMoveRequestCancel();
        if (next && CanGoNext(ctx))
            GoNext(ctx);
        else if (prev && CanGoPrevious(ctx))
            GoPrevious(ctx);

        if (ImGui::IsKeyPressed(ImGuiKey_Home, false))
            ctx.viewer.GoToPage(0);
        if (ImGui::IsKeyPressed(ImGuiKey_End, false))
            ctx.viewer.GoToPage(ctx.viewer.GetPageCount() - 1);
    }

    if (ui.performMode)
    {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            ExitPerformMode(ctx);
        if (ImGui::IsKeyPressed(ImGuiKey_N, false))
            ui.perfShowNotes = !ui.perfShowNotes;
        if (ImGui::IsKeyPressed(ImGuiKey_F, false))
            ui.perfFullscreen = !ui.perfFullscreen;
        if (ImGui::IsKeyPressed(ImGuiKey_U, false))
            ui.perfShowNextUp = !ui.perfShowNextUp;
    }
}

// =============================================================================
// Frame
// =============================================================================

static void RenderNotice(const AppUiState &ui, const ImGuiViewport *viewport)
{
    if (ImGui::GetTime() >= ui.noticeUntil)
        return;
    const float padX = Ui(16.0f);
    const float padY = Ui(10.0f);
    const float maxW = viewport->Size.x * 0.8f;
    const ImVec2 ts = ImGui::CalcTextSize(ui.notice.c_str(), nullptr, false, maxW);
    const ImVec2 min(viewport->Pos.x + (viewport->Size.x - ts.x) * 0.5f - padX,
                     viewport->Pos.y + Ui(24.0f));
    const ImVec2 max(min.x + ts.x + padX * 2.0f, min.y + ts.y + padY * 2.0f);
    ImDrawList *fg = ImGui::GetForegroundDrawList();
    fg->AddRectFilled(min, max, ImGui::GetColorU32(Theme::Raised), 4.0f);
    fg->AddRect(min, max, ImGui::GetColorU32(Theme::Danger), 4.0f);
    fg->AddText(nullptr, 0.0f, ImVec2(min.x + padX, min.y + padY),
                ImGui::GetColorU32(Theme::Text), ui.notice.c_str(), nullptr, maxW);
}

bool IsRepeatedClick()
{
    return ImGui::IsMouseReleased(ImGuiMouseButton_Left) &&
           ImGui::GetIO().MouseClickedLastCount[ImGuiMouseButton_Left] > 1;
}

bool BeginPrompt(const char *title, bool &open, ImGuiWindowFlags flags)
{
    if (open)
        ImGui::OpenPopup(title);
    open = false;
    return ImGui::BeginPopupModal(title, nullptr,
                                  ImGuiWindowFlags_AlwaysAutoResize | flags);
}

static void RenderUnsavedPopup(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    if (BeginPrompt("Unsaved changes", ui.unsavedPromptOpen))
    {
        ImGui::TextUnformatted("Save changes to your setlists before closing?");
        if (ui.saveFailed)
            ImGui::TextColored(Theme::Danger, "The setlists could not be saved.");
        ImGui::Spacing();
        if (PrimaryButton("Save", ImVec2(Ui(110.0f), 0.0f)) && SaveSetlistsNow(ctx))
        {
            ui.exitRequested = true;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (DangerButton("Don't save", ImVec2(Ui(130.0f), 0.0f)))
        {
            ui.discardOnExit = true;
            ui.exitRequested = true;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (SecondaryButton("Cancel", ImVec2(Ui(110.0f), 0.0f)))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

static void RenderLoadFailedPopup(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    if (BeginPrompt("Setlists not loaded", ui.loadFailedPromptOpen))
    {
        ImGui::TextUnformatted(
            "Your saved setlists could not be read. The file may be damaged,\n"
            "or it may come from a newer version of PDF Manager.\n\n"
            "The file has not been changed. If you save new setlists, the old\n"
            "file is kept, with .unreadable added to its name if needed:");
        ImGui::TextDisabled("%s", ctx.setlists.GetUnreadableSaveFile().c_str());
        ImGui::Spacing();
        if (PrimaryButton("OK", ImVec2(Ui(120.0f), 0.0f)))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

void RenderApp(AppContext &ctx)
{
    AppUiState &ui = ctx.ui;
    const ImGuiIO &io = ImGui::GetIO();
    const ImGuiViewport *viewport = ImGui::GetMainViewport();

    if (ui.performMode && !ctx.viewer.IsLoaded())
        ExitPerformMode(ctx);

    if (ui.performMode)
    {
        if (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f)
            ui.perfLastActivity = ImGui::GetTime();
        RenderPerformanceMode(ctx, viewport);
    }
    else
    {
        const Layout layout = ComputeLayout(ctx, viewport);
        // Shows through the gaps that panes leave between each other.
        ImGui::GetBackgroundDrawList()->AddRectFilled(
            viewport->Pos,
            ImVec2(viewport->Pos.x + viewport->Size.x,
                   viewport->Pos.y + viewport->Size.y),
            ImGui::GetColorU32(Theme::Divider));
        RenderPanel(ctx, layout);
        RenderAddSongs(ctx, layout);
        RenderToolbar(ctx, layout);
        RenderPageStrip(ctx, layout);
        RenderCanvas(ctx, layout);
        RenderSongDetails(ctx, layout);
        HandlePanelEdge(ui, layout);
        RenderSettingsPopup(ui);
        RenderLoadFailedPopup(ctx);
        RenderUnsavedPopup(ctx);
    }
    RenderNotice(ui, viewport);

    RunLater();
    // The edited field may have gone away without a final event. Holding a
    // button such as the tempo's + is one edit too.
    if (!IsEditingText() && !ImGui::IsMouseDown(ImGuiMouseButton_Left))
        CommitTyping(ctx);
    HandleGlobalShortcuts(ctx);
    TickAutosave(ctx);
    PrepareNextSong(ctx);
}
