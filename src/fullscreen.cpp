#include "fullscreen.h"

#include <GLFW/glfw3.h>

#include <algorithm>

#ifdef __APPLE__
#include "macos_window.h"
#endif

namespace
{
struct Rect
{
    int x = 0, y = 0, width = 0, height = 0;
};

Rect WindowRect(GLFWwindow *window)
{
    Rect rect;
    glfwGetWindowPos(window, &rect.x, &rect.y);
    glfwGetWindowSize(window, &rect.width, &rect.height);
    return rect;
}

/** The screen that shows most of the area. False if none shows any of it. */
bool FindScreen(const Rect &area, Rect &screen)
{
    int count = 0;
    GLFWmonitor **monitors = glfwGetMonitors(&count);
    long long best = 0;
    for (int i = 0; i < count; i++)
    {
        const GLFWvidmode *mode = glfwGetVideoMode(monitors[i]);
        if (!mode)
            continue;
        Rect r;
        glfwGetMonitorPos(monitors[i], &r.x, &r.y);
        r.width = mode->width;
        r.height = mode->height;
        const long long w = (std::min)(area.x + area.width, r.x + r.width) -
                            (std::max)(area.x, r.x);
        const long long h = (std::min)(area.y + area.height, r.y + r.height) -
                            (std::max)(area.y, r.y);
        if (w > 0 && h > 0 && w * h > best)
        {
            best = w * h;
            screen = r;
        }
    }
    return best > 0;
}

void Place(GLFWwindow *window, const Rect &rect)
{
    glfwSetWindowPos(window, rect.x, rect.y);
    glfwSetWindowSize(window, rect.width, rect.height);
}
} // namespace

void SetPerformFullscreen(GLFWwindow *window, bool on)
{
    static bool active = false;
    static bool wasMaximized = false;
    static Rect before;
    if (on == active)
        return;
    active = on;

    // This is a borderless window rather than the system's own full screen,
    // which can stop accepting input on macOS (see macos_window.mm).
    if (on)
    {
        Rect screen;
        const bool found = FindScreen(WindowRect(window), screen);
        wasMaximized = glfwGetWindowAttrib(window, GLFW_MAXIMIZED) != 0;
        if (wasMaximized)
            glfwRestoreWindow(window);
        before = WindowRect(window);
        if (!found)
            return; // Perform still fills the window.
        glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_FALSE);
#ifdef __APPLE__
        SetMacOSMenuBarHidden(true);
#endif
        Place(window, screen);
        glfwFocusWindow(window);
        return;
    }

#ifdef __APPLE__
    SetMacOSMenuBarHidden(false);
#endif
    glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_TRUE);
    // The screen the window was on may have been unplugged.
    Rect screen;
    if (!FindScreen(before, screen))
    {
        if (GLFWmonitor *monitor = glfwGetPrimaryMonitor())
        {
            int x = 0, y = 0;
            glfwGetMonitorWorkarea(monitor, &x, &y, nullptr, nullptr);
            before.x = x + 60;
            before.y = y + 60;
        }
    }
    Place(window, before);
    if (wasMaximized)
        glfwMaximizeWindow(window);
}
