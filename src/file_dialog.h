#pragma once

#include <string>

/** Native dialogs. See file_dialog_windows.cpp and file_dialog_macos.mm. */
namespace FileDialog
{
/**
 * Ask for a folder. `path` (UTF-8) is left empty if the user cancels.
 * Returns false if the dialog can't be shown.
 */
bool OpenFolder(std::string &path);
}
