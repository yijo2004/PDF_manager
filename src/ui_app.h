#pragma once

#include "imgui.h"
#include "ui_state.h"

#ifdef __APPLE__
#define SC(key) "Cmd+" key
#else
#define SC(key) "Ctrl+" key
#endif

/** Screen regions for the normal (non-performance) layout. */
struct Layout
{
    ImVec2 origin;        // work area origin
    ImVec2 size;          // work area size
    float toolbarH = 0.0f;
    float sidebarW = 0.0f;
    float stripW = 0.0f; // page thumbnail strip
    float inspectorW = 0.0f;
    bool hasInspectorTarget = false;

    float BodyY() const { return origin.y + toolbarH; }
    float BodyH() const { return size.y - toolbarH; }
    float StripX() const { return origin.x + sidebarW; }
    float CanvasX() const { return origin.x + sidebarW + stripW; }
    float CanvasW() const { return size.x - sidebarW - stripW - inspectorW; }
};

Layout ComputeLayout(const AppContext &ctx, const ImGuiViewport *viewport);

/** Draw the whole UI for one frame (normal layout or performance mode). */
void RenderApp(AppContext &ctx);

// ui_settings.cpp
void RenderSettingsPopup(AppUiState &ui);

// ui_sidebar.cpp
void RenderSidebar(AppContext &ctx, const Layout &layout);
void RenderPageStrip(AppContext &ctx, const Layout &layout);

// ui_viewer.cpp
void RenderToolbar(AppContext &ctx, const Layout &layout);
void RenderCanvas(AppContext &ctx, const Layout &layout);
void RenderPerformanceMode(AppContext &ctx, const ImGuiViewport *viewport);

// ui_inspector.cpp
void RenderInspector(AppContext &ctx, const Layout &layout);
