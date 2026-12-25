#pragma once

struct GLFWwindow;

void ConfigureMacOSWindow(GLFWwindow *window);
/** Hide or show the Dock and menu bar while this app is in front. */
void SetMacOSMenuBarHidden(bool hidden);
