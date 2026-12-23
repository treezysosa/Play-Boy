#define NOMINMAX
// Only registered on ephemeral hosted CI runners. This replaces the clipboard.
#include <windows.h>
#include <shlobj.h>
#include <string>
#include <fstream>
#include <filesystem>
#include "../src/Midi.h"

bool copyFileList(const wchar_t *, void *);
int main() {
    auto path = std::filesystem::temp_directory_path() / L"Play Boy \u266b.mid";
    pb::Pattern pattern;
    pb::generate(pattern);
    auto bytes = pb::midi(pattern, 120, 1);
    {
        std::ofstream file(path, std::ios::binary);
        if (!file.write(reinterpret_cast<const char *>(bytes.data()), bytes.size()))
            return 1;
    }
    HWND window = CreateWindowW(L"STATIC", L"Clipboard test", 0, 0, 0, 1, 1, HWND_MESSAGE, nullptr,
                                nullptr, nullptr);
    if (!window || !copyFileList(path.c_str(), window) || !OpenClipboard(window))
        return 2;
    auto data = static_cast<HDROP>(GetClipboardData(CF_HDROP));
    wchar_t actual[1024]{};
    bool ok = data && DragQueryFileW(data, 0xffffffff, nullptr, 0) == 1 &&
              DragQueryFileW(data, 0, actual, 1024) > 0 && path == actual &&
              std::filesystem::exists(actual);
    EmptyClipboard();
    CloseClipboard();
    DestroyWindow(window);
    std::filesystem::remove(path);
    return ok ? 0 : 3;
}
