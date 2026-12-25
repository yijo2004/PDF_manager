#pragma once

struct GLFWwindow;

/**
 * Cover the whole screen without borders, or go back to the window from before.
 * Safe to call every frame. Call it outside the ImGui frame.
 */
void SetPerformFullscreen(GLFWwindow *window, bool on);
