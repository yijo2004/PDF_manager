#include "file_dialog.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <objbase.h>
#include <shobjidl.h>

#include <filesystem>

#include "path_utils.h"

namespace
{
/** COM for as long as the dialog needs it. */
struct ComScope
{
    // Fails if COM is already set up differently on this thread. It can still be
    // used then, but must not be uninitialized here.
    const HRESULT result = CoInitializeEx(
        nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

    ~ComScope()
    {
        if (SUCCEEDED(result))
            CoUninitialize();
    }
};

HRESULT ChooseFolder(IFileDialog &dialog, std::string &path)
{
    DWORD options = 0;
    HRESULT hr = dialog.GetOptions(&options);
    if (SUCCEEDED(hr))
        hr = dialog.SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    if (SUCCEEDED(hr))
        hr = dialog.SetTitle(L"Select PDF Folder");
    if (SUCCEEDED(hr))
        hr = dialog.Show(nullptr);

    IShellItem *item = nullptr;
    if (SUCCEEDED(hr))
        hr = dialog.GetResult(&item);
    if (FAILED(hr))
        return hr;

    PWSTR chosen = nullptr;
    hr = item->GetDisplayName(SIGDN_FILESYSPATH, &chosen);
    if (SUCCEEDED(hr))
    {
        path = PathToUtf8(std::filesystem::path(chosen));
        CoTaskMemFree(chosen);
    }
    item->Release();
    return hr;
}
} // namespace

bool FileDialog::OpenFolder(std::string &path)
{
    path.clear();
    const ComScope com;
    IFileDialog *dialog = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr,
                                  CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));
    if (SUCCEEDED(hr))
    {
        hr = ChooseFolder(*dialog, path);
        dialog->Release();
    }
    return SUCCEEDED(hr) || hr == HRESULT_FROM_WIN32(ERROR_CANCELLED);
}
