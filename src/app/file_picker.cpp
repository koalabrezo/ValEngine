#include "app/file_picker.h"
#include "app/window.h"
#include "game/ui/language.h"
#include <chrono>
#include <shellapi.h>
#include <shobjidl.h>
#include <wrl/client.h>

static std::vector<std::filesystem::path> ask(HWND owner, bool pictures, std::wstring title, std::wstring kind, std::wstring all) {
    std::vector<std::filesystem::path> chosen;
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return chosen;
    {
        Microsoft::WRL::ComPtr<IFileOpenDialog> dialog;
        Microsoft::WRL::ComPtr<IShellItemArray> items;
        const COMDLG_FILTERSPEC videos[] = {{kind.c_str(), L"*.mp4;*.m4v;*.mov;*.mkv;*.webm;*.avi;*.wmv"}, {all.c_str(), L"*.*"}};
        const COMDLG_FILTERSPEC images[] = {{kind.c_str(), L"*.png;*.jpg;*.jpeg;*.bmp;*.webp;*.tif;*.tiff"}};
        DWORD options = 0, count = 0;
        if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))
            && SUCCEEDED(pictures ? dialog->SetFileTypes(1, images) : dialog->SetFileTypes(2, videos))
            && SUCCEEDED(dialog->SetTitle(title.c_str()))
            && SUCCEEDED(dialog->GetOptions(&options)) && SUCCEEDED(dialog->SetOptions(options | FOS_FORCEFILESYSTEM | (pictures ? FOS_ALLOWMULTISELECT : 0)))
            && SUCCEEDED(dialog->Show(owner)) && SUCCEEDED(dialog->GetResults(&items)) && SUCCEEDED(items->GetCount(&count)))
            for (DWORD k = 0; k < count; k++) {
                Microsoft::WRL::ComPtr<IShellItem> item;
                PWSTR name = nullptr;
                if (FAILED(items->GetItemAt(k, &item)) || FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &name))) continue;
                chosen.emplace_back(name);
                CoTaskMemFree(name);
            }
    }
    CoUninitialize();
    return chosen;
}

void FilePicker::open(HWND owner) {
    if (!ui.unattended && !choice_.valid())
        choice_ = std::async(std::launch::async, ask, owner, false, windowText(tr("Choose the video of the song")),
            windowText(tr("Videos")), windowText(tr("All files")));
}

void FilePicker::openPictures(HWND owner) {
    if (!ui.unattended && !choice_.valid())
        choice_ = std::async(std::launch::async, ask, owner, true, windowText(tr("Choose the pictures")), windowText(tr("Pictures")), std::wstring());
}

std::vector<std::filesystem::path> FilePicker::pollAll() {
    if (!choice_.valid() || choice_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return {};
    return choice_.get();
}

bool recycle(const std::filesystem::path& file) {
    std::wstring names = file.wstring();
    names.push_back(0);
    SHFILEOPSTRUCTW op{};
    op.wFunc = FO_DELETE;
    op.pFrom = names.c_str();
    op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI | FOF_WANTNUKEWARNING;
    return SHFileOperationW(&op) == 0 && !op.fAnyOperationsAborted;
}

std::filesystem::path FilePicker::poll() {
    const auto all = pollAll();
    return all.empty() ? std::filesystem::path() : all[0];
}
