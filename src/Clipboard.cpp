#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <cstring>
bool copyFileList(const wchar_t *path, void *window) {
    auto bytes = (wcslen(path) + 1) * sizeof(wchar_t);
    auto memory = GlobalAlloc(GHND, sizeof(DROPFILES) + bytes + sizeof(wchar_t));
    if (!memory)
        return false;
    auto *drop = static_cast<DROPFILES *>(GlobalLock(memory));
    if (!drop) {
        GlobalFree(memory);
        return false;
    }
    drop->pFiles = sizeof(DROPFILES);
    drop->fWide = TRUE;
    memcpy(drop + 1, path, bytes);
    GlobalUnlock(memory);
    bool ok = false;
    if (window && OpenClipboard(static_cast<HWND>(window))) {
        ok = EmptyClipboard() && SetClipboardData(CF_HDROP, memory);
        CloseClipboard();
    }
    if (!ok)
        GlobalFree(memory);
    return ok;
}
