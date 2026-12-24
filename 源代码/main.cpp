#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <gdiplus.h>
#include <string>
#include <algorithm>
#include <vector>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "msimg32.lib")
#pragma comment(lib, "gdiplus.lib")

namespace {
constexpr wchar_t kAppName[] = L"截图宝";
constexpr wchar_t kMutexName[] = L"kaifa15_Screenshot_SingleInstance_2026";
constexpr UINT WM_TRAY = WM_APP + 1;
constexpr int ID_HOTKEY = 1001;
constexpr int ID_HOTKEY_FILE = 1002;
constexpr int ID_TRAY_CAPTURE = 3001;
constexpr int ID_TRAY_CAPTURE_FILE = 3002;
constexpr int ID_TRAY_LAST_TO_FILE = 3003;
constexpr int ID_TRAY_LAST_TO_IMAGE = 3004;
constexpr int ID_TRAY_SETTINGS = 3005;
constexpr int ID_TRAY_EXIT = 3006;
constexpr int ID_SETTINGS_SAVE = 4001;
constexpr int ID_SETTINGS_CANCEL = 4002;
constexpr int ID_SETTINGS_ALT = 4101;
constexpr int ID_SETTINGS_CTRL = 4102;
constexpr int ID_SETTINGS_SHIFT = 4103;
constexpr int ID_SETTINGS_WIN = 4104;
constexpr int ID_SETTINGS_KEY = 4105;
constexpr int ID_SETTINGS_STARTUP = 4106;
constexpr int ID_SETTINGS_FLOAT = 4107;
constexpr int ID_SETTINGS_FORMAT = 4108;
constexpr int ID_SETTINGS_FILE_ALT = 4201;
constexpr int ID_SETTINGS_FILE_CTRL = 4202;
constexpr int ID_SETTINGS_FILE_SHIFT = 4203;
constexpr int ID_SETTINGS_FILE_WIN = 4204;
constexpr int ID_SETTINGS_FILE_KEY = 4205;
constexpr int IDI_APP_ICON = 2;

enum ImageFormat { FMT_PNG = 0, FMT_JPG = 1, FMT_BMP = 2 };
enum CopyMode { COPY_IMAGE = 0, COPY_FILE = 1 };

struct KeyItem { const wchar_t* name; UINT vk; };
const KeyItem kKeys[] = {
    {L"A", 'A'}, {L"B", 'B'}, {L"C", 'C'}, {L"D", 'D'}, {L"E", 'E'}, {L"F", 'F'},
    {L"G", 'G'}, {L"H", 'H'}, {L"I", 'I'}, {L"J", 'J'}, {L"K", 'K'}, {L"L", 'L'},
    {L"M", 'M'}, {L"N", 'N'}, {L"O", 'O'}, {L"P", 'P'}, {L"Q", 'Q'}, {L"R", 'R'},
    {L"S", 'S'}, {L"T", 'T'}, {L"U", 'U'}, {L"V", 'V'}, {L"W", 'W'}, {L"X", 'X'},
    {L"Y", 'Y'}, {L"Z", 'Z'}, {L"0", '0'}, {L"1", '1'}, {L"2", '2'}, {L"3", '3'},
    {L"4", '4'}, {L"5", '5'}, {L"6", '6'}, {L"7", '7'}, {L"8", '8'}, {L"9", '9'},
    {L"F1", VK_F1}, {L"F2", VK_F2}, {L"F3", VK_F3}, {L"F4", VK_F4}, {L"F5", VK_F5},
    {L"F6", VK_F6}, {L"F7", VK_F7}, {L"F8", VK_F8}, {L"F9", VK_F9}, {L"F10", VK_F10},
    {L"F11", VK_F11}, {L"F12", VK_F12}
};

struct AppSettings {
    UINT modifiers = MOD_ALT;
    UINT vk = 'A';
    UINT fileModifiers = MOD_ALT | MOD_SHIFT;
    UINT fileVk = 'A';
    bool startup = false;
    bool floating = false;
    int imageFormat = FMT_PNG;
};

HINSTANCE g_instance = nullptr;
HWND g_mainWindow = nullptr;
HWND g_settingsWindow = nullptr;
HWND g_floatWindow = nullptr;
HWND g_overlayWindow = nullptr;
HBITMAP g_captureBitmap = nullptr;
int g_virtualX = 0, g_virtualY = 0, g_virtualW = 0, g_virtualH = 0;
POINT g_selectStart{}, g_selectCurrent{};
bool g_selecting = false;
CopyMode g_captureMode = COPY_IMAGE;
std::wstring g_lastImagePath;
AppSettings g_settings;
NOTIFYICONDATAW g_tray{};

void StartSelection(CopyMode mode = COPY_IMAGE);
void OpenSettings();
void ShowTrayMenu();
void UpdateFloatingWindow();
void PaintOverlay(HWND hwnd);

std::wstring AppDataDirectory() {
    wchar_t path[MAX_PATH]{};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, path))) {
        std::wstring dir = std::wstring(path) + L"\\kaifa15";
        CreateDirectoryW(dir.c_str(), nullptr);
        return dir;
    }
    return L".";
}
std::wstring SettingsPath() { return AppDataDirectory() + L"\\settings.ini"; }

void LoadSettings() {
    const std::wstring path = SettingsPath();
    g_settings.modifiers = GetPrivateProfileIntW(L"shortcut", L"modifiers", MOD_ALT, path.c_str());
    g_settings.vk = GetPrivateProfileIntW(L"shortcut", L"key", 'A', path.c_str());
    g_settings.fileModifiers = GetPrivateProfileIntW(L"file_shortcut", L"modifiers", MOD_ALT | MOD_SHIFT, path.c_str());
    g_settings.fileVk = GetPrivateProfileIntW(L"file_shortcut", L"key", 'A', path.c_str());
    g_settings.startup = GetPrivateProfileIntW(L"general", L"startup", 0, path.c_str()) != 0;
    g_settings.floating = GetPrivateProfileIntW(L"general", L"floating", 0, path.c_str()) != 0;
    g_settings.imageFormat = GetPrivateProfileIntW(L"general", L"format", FMT_PNG, path.c_str());
    if (g_settings.imageFormat < FMT_PNG || g_settings.imageFormat > FMT_BMP) g_settings.imageFormat = FMT_PNG;
    if ((g_settings.modifiers & (MOD_ALT | MOD_CONTROL | MOD_SHIFT | MOD_WIN)) == 0) g_settings.modifiers = MOD_ALT;
    if (g_settings.vk == 0) g_settings.vk = 'A';
    if ((g_settings.fileModifiers & (MOD_ALT | MOD_CONTROL | MOD_SHIFT | MOD_WIN)) == 0) g_settings.fileModifiers = MOD_ALT | MOD_SHIFT;
    if (g_settings.fileVk == 0) g_settings.fileVk = 'A';
    if (g_settings.modifiers == g_settings.fileModifiers && g_settings.vk == g_settings.fileVk) {
        g_settings.fileModifiers = (g_settings.modifiers & MOD_SHIFT) ? (MOD_ALT | MOD_CONTROL) : (g_settings.modifiers | MOD_SHIFT);
    }
}
void SaveSettings() {
    const std::wstring path = SettingsPath();
    wchar_t value[32]{};
    wsprintfW(value, L"%u", g_settings.modifiers);
    WritePrivateProfileStringW(L"shortcut", L"modifiers", value, path.c_str());
    wsprintfW(value, L"%u", g_settings.vk);
    WritePrivateProfileStringW(L"shortcut", L"key", value, path.c_str());
    wsprintfW(value, L"%u", g_settings.fileModifiers);
    WritePrivateProfileStringW(L"file_shortcut", L"modifiers", value, path.c_str());
    wsprintfW(value, L"%u", g_settings.fileVk);
    WritePrivateProfileStringW(L"file_shortcut", L"key", value, path.c_str());
    WritePrivateProfileStringW(L"general", L"startup", g_settings.startup ? L"1" : L"0", path.c_str());
    WritePrivateProfileStringW(L"general", L"floating", g_settings.floating ? L"1" : L"0", path.c_str());
    wsprintfW(value, L"%d", g_settings.imageFormat);
    WritePrivateProfileStringW(L"general", L"format", value, path.c_str());
    // 清理旧版互斥开关残留
    WritePrivateProfileStringW(L"general", L"copy_file", nullptr, path.c_str());
}
std::wstring ExecutablePath() {
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    return path;
}

bool IsStartupEnabled() {
    HKEY key = nullptr; bool enabled = false;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_READ, &key) == ERROR_SUCCESS) {
        wchar_t value[MAX_PATH * 2]{}; DWORD size = sizeof(value), type = 0;
        if (RegQueryValueExW(key, L"kaifa15", nullptr, &type, reinterpret_cast<BYTE*>(value), &size) == ERROR_SUCCESS) enabled = value[0] != L'\0';
        RegCloseKey(key);
    }
    return enabled;
}
void SetStartupEnabled(bool enabled) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS) return;
    if (enabled) {
        std::wstring command = L"\"" + ExecutablePath() + L"\"";
        RegSetValueExW(key, L"kaifa15", 0, REG_SZ, reinterpret_cast<const BYTE*>(command.c_str()), static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t)));
    } else RegDeleteValueW(key, L"kaifa15");
    RegCloseKey(key);
}

std::wstring FormatShortcut(UINT modifiers, UINT vk) {
    std::wstring text;
    if (modifiers & MOD_CONTROL) text += L"Ctrl+";
    if (modifiers & MOD_ALT) text += L"Alt+";
    if (modifiers & MOD_SHIFT) text += L"Shift+";
    if (modifiers & MOD_WIN) text += L"Win+";
    for (const auto& item : kKeys) if (item.vk == vk) { text += item.name; break; }
    return text;
}
std::wstring ShortcutText(const AppSettings& settings) { return FormatShortcut(settings.modifiers, settings.vk); }
std::wstring FileShortcutText(const AppSettings& settings) { return FormatShortcut(settings.fileModifiers, settings.fileVk); }
void ShowTrayTip(const wchar_t* title, const wchar_t* message) {
    if (!g_mainWindow) return;
    g_tray.uFlags = NIF_INFO;
    lstrcpynW(g_tray.szInfoTitle, title, ARRAYSIZE(g_tray.szInfoTitle));
    lstrcpynW(g_tray.szInfo, message, ARRAYSIZE(g_tray.szInfo));
    g_tray.dwInfoFlags = NIIF_INFO;
    Shell_NotifyIconW(NIM_MODIFY, &g_tray);
}
void AddTrayIcon() {
    ZeroMemory(&g_tray, sizeof(g_tray));
    g_tray.cbSize = sizeof(g_tray); g_tray.hWnd = g_mainWindow; g_tray.uID = 1;
    g_tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP; g_tray.uCallbackMessage = WM_TRAY;
    g_tray.hIcon = LoadIconW(g_instance, MAKEINTRESOURCEW(IDI_APP_ICON));
    if (!g_tray.hIcon) g_tray.hIcon = LoadIconW(nullptr, reinterpret_cast<LPCWSTR>(IDI_APPLICATION));
    lstrcpynW(g_tray.szTip, kAppName, ARRAYSIZE(g_tray.szTip));
    Shell_NotifyIconW(NIM_ADD, &g_tray);
}
void RemoveTrayIcon() { Shell_NotifyIconW(NIM_DELETE, &g_tray); }
bool PutFilePathOnClipboard(const std::wstring& imagePath);
bool PutLastImageAsImageOnClipboard();

void ShowTrayMenu() {
    HMENU menu = CreatePopupMenu(); if (!menu) return;
    std::wstring captureImgText = L"截图（贴微信/对话框）  " + ShortcutText(g_settings);
    std::wstring captureFileText = L"截图为文件（贴文件夹）  " + FileShortcutText(g_settings);
    const bool hasLast = !g_lastImagePath.empty() && GetFileAttributesW(g_lastImagePath.c_str()) != INVALID_FILE_ATTRIBUTES;
    AppendMenuW(menu, MF_STRING, ID_TRAY_CAPTURE, captureImgText.c_str());
    AppendMenuW(menu, MF_STRING, ID_TRAY_CAPTURE_FILE, captureFileText.c_str());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (hasLast ? MF_ENABLED : MF_GRAYED), ID_TRAY_LAST_TO_FILE, L"将上次截图复制为文件（贴文件夹）");
    AppendMenuW(menu, MF_STRING | (hasLast ? MF_ENABLED : MF_GRAYED), ID_TRAY_LAST_TO_IMAGE, L"将上次截图复制为图片（贴微信）");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_TRAY_SETTINGS, L"设置");
    AppendMenuW(menu, MF_STRING, ID_TRAY_EXIT, L"退出");
    POINT pt{}; GetCursorPos(&pt); SetForegroundWindow(g_mainWindow);
    UINT result = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, g_mainWindow, nullptr);
    PostMessageW(g_mainWindow, WM_NULL, 0, 0); DestroyMenu(menu);
    if (result == ID_TRAY_CAPTURE) PostMessageW(g_mainWindow, WM_HOTKEY, ID_HOTKEY, 0);
    else if (result == ID_TRAY_CAPTURE_FILE) PostMessageW(g_mainWindow, WM_HOTKEY, ID_HOTKEY_FILE, 0);
    else if (result == ID_TRAY_LAST_TO_FILE) {
        if (PutFilePathOnClipboard(g_lastImagePath)) ShowTrayTip(kAppName, L"已将上次截图切换为文件（可贴本机/远程文件夹）");
        else ShowTrayTip(kAppName, L"转换失败：未找到上次截图文件");
    }
    else if (result == ID_TRAY_LAST_TO_IMAGE) {
        if (PutLastImageAsImageOnClipboard()) ShowTrayTip(kAppName, L"已将上次截图切换为图片（可贴本机/远程微信）");
        else ShowTrayTip(kAppName, L"转换失败：无法读取上次截图文件");
    }
    else if (result == ID_TRAY_SETTINGS) PostMessageW(g_mainWindow, WM_COMMAND, ID_TRAY_SETTINGS, 0);
    else if (result == ID_TRAY_EXIT) PostMessageW(g_mainWindow, WM_CLOSE, 0, 0);
}

HBITMAP CaptureVirtualScreen() {
    g_virtualX = GetSystemMetrics(SM_XVIRTUALSCREEN); g_virtualY = GetSystemMetrics(SM_YVIRTUALSCREEN);
    g_virtualW = GetSystemMetrics(SM_CXVIRTUALSCREEN); g_virtualH = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    HDC screen = GetDC(nullptr), memory = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, g_virtualW, g_virtualH);
    if (bitmap) { HGDIOBJ old = SelectObject(memory, bitmap); BitBlt(memory, 0, 0, g_virtualW, g_virtualH, screen, g_virtualX, g_virtualY, SRCCOPY | CAPTUREBLT); SelectObject(memory, old); }
    DeleteDC(memory); ReleaseDC(nullptr, screen); return bitmap;
}

HGLOBAL CreateDibClipboardData(HDC dc, HBITMAP bitmap, int width, int height) {
    // 使用 24-bit BI_RGB（每行 4 字节对齐），避免 32-bit 截屏 Alpha 字节全为 0 导致远程端/微信识别为透明或无效图。
    const SIZE_T stride = (static_cast<SIZE_T>(width) * 3 + 3) & ~static_cast<SIZE_T>(3);
    const SIZE_T imageBytes = stride * static_cast<SIZE_T>(height);
    BITMAPINFOHEADER header{};
    header.biSize = sizeof(header);
    header.biWidth = width;
    header.biHeight = height;
    header.biPlanes = 1;
    header.biBitCount = 24;
    header.biCompression = BI_RGB;
    header.biSizeImage = static_cast<DWORD>(imageBytes);
    const SIZE_T totalBytes = sizeof(header) + imageBytes;
    HGLOBAL data = GlobalAlloc(GHND, totalBytes);
    if (!data) return nullptr;
    auto* bytes = static_cast<BYTE*>(GlobalLock(data));
    if (!bytes) { GlobalFree(data); return nullptr; }
    CopyMemory(bytes, &header, sizeof(header));
    BITMAPINFO info{};
    info.bmiHeader = header;
    const int copiedLines = GetDIBits(dc, bitmap, 0, height, bytes + sizeof(header), &info, DIB_RGB_COLORS);
    GlobalUnlock(data);
    if (copiedLines != height) { GlobalFree(data); return nullptr; }
    return data;
}

HGLOBAL CreatePngClipboardData(HBITMAP bitmap, const CLSID& pngClsid) {
    IStream* stream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) || !stream) return nullptr;
    Gdiplus::Bitmap* bmp = Gdiplus::Bitmap::FromHBITMAP(bitmap, nullptr);
    HGLOBAL out = nullptr;
    if (bmp) {
        if (bmp->Save(stream, &pngClsid, nullptr) == Gdiplus::Ok) {
            HGLOBAL streamMem = nullptr;
            if (SUCCEEDED(GetHGlobalFromStream(stream, &streamMem)) && streamMem) {
                STATSTG stat{};
                if (SUCCEEDED(stream->Stat(&stat, STATFLAG_NONAME)) && stat.cbSize.QuadPart > 0) {
                    const SIZE_T sz = static_cast<SIZE_T>(stat.cbSize.QuadPart);
                    void* src = GlobalLock(streamMem);
                    if (src) {
                        out = GlobalAlloc(GHND, sz);
                        if (out) {
                            void* dst = GlobalLock(out);
                            if (dst) { CopyMemory(dst, src, sz); GlobalUnlock(out); }
                            else { GlobalFree(out); out = nullptr; }
                        }
                        GlobalUnlock(streamMem);
                    }
                }
            }
        }
        delete bmp;
    }
    stream->Release();
    return out;
}

bool FindEncoderClsid(const wchar_t* mime, CLSID& outClsid) {
    UINT num = 0, size = 0;
    Gdiplus::GetImageEncodersSize(&num, &size);
    if (size == 0) return false;
    std::vector<BYTE> buf(size);
    auto* encoders = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buf.data());
    if (Gdiplus::GetImageEncoders(num, size, encoders) != Gdiplus::Ok) return false;
    for (UINT i = 0; i < num; ++i) {
        if (wcscmp(encoders[i].MimeType, mime) == 0) {
            outClsid = encoders[i].Clsid;
            return true;
        }
    }
    return false;
}

bool OpenClipboardWithRetry() {
    for (int attempt = 0; attempt < 5; ++attempt) {
        if (OpenClipboard(g_mainWindow) != FALSE) return true;
        Sleep(30);
    }
    return false;
}

// 纯图片模式：写入 24-bit CF_DIB + PNG + CF_BITMAP，绝不写入 CF_HDROP，
// 避免 RDP / 虚拟机剪贴板重定向走文件流导致远程微信等对话框无法按图片粘贴。
bool PutBitmapAsImageClipboard(HDC dc, HBITMAP& bitmap, int width, int height) {
    if (!bitmap || width < 1 || height < 1) return false;
    CLSID pngClsid{};
    const bool hasPngClsid = FindEncoderClsid(L"image/png", pngClsid);
    HGLOBAL dibData = CreateDibClipboardData(dc, bitmap, width, height);
    HGLOBAL pngData = hasPngClsid ? CreatePngClipboardData(bitmap, pngClsid) : nullptr;
    const UINT cfPng = RegisterClipboardFormatW(L"PNG");
    bool success = false;
    if (OpenClipboardWithRetry()) {
        EmptyClipboard();
        if (dibData) {
            if (!SetClipboardData(CF_DIB, dibData)) GlobalFree(dibData);
            else { dibData = nullptr; success = true; }
        }
        if (pngData && cfPng) {
            if (!SetClipboardData(cfPng, pngData)) GlobalFree(pngData);
            else { pngData = nullptr; success = true; }
        }
        if (SetClipboardData(CF_BITMAP, bitmap)) {
            bitmap = nullptr;
            success = true;
        }
        CloseClipboard();
    }
    if (dibData) GlobalFree(dibData);
    if (pngData) GlobalFree(pngData);
    return success;
}

// 纯文件模式：仅写入 CF_HDROP，保证本机与远程电脑/虚拟机文件夹均可直接 Ctrl+V 粘贴出文件。
bool PutFilePathOnClipboard(const std::wstring& imagePath) {
    if (imagePath.empty() || GetFileAttributesW(imagePath.c_str()) == INVALID_FILE_ATTRIBUTES) return false;
    const SIZE_T pathBytes = (imagePath.size() + 1) * sizeof(wchar_t);
    HGLOBAL dropData = GlobalAlloc(GHND, sizeof(DROPFILES) + pathBytes + sizeof(wchar_t));
    if (!dropData) return false;
    auto* drop = static_cast<DROPFILES*>(GlobalLock(dropData));
    if (!drop) { GlobalFree(dropData); return false; }
    drop->pFiles = sizeof(DROPFILES);
    drop->fWide = TRUE;
    wchar_t* path = reinterpret_cast<wchar_t*>(reinterpret_cast<BYTE*>(drop) + sizeof(DROPFILES));
    CopyMemory(path, imagePath.c_str(), pathBytes);
    path[imagePath.size() + 1] = L'\0';
    GlobalUnlock(dropData);

    bool success = false;
    if (OpenClipboardWithRetry()) {
        EmptyClipboard();
        if (SetClipboardData(CF_HDROP, dropData)) {
            dropData = nullptr;
            success = true;
        }
        CloseClipboard();
    }
    if (dropData) GlobalFree(dropData);
    return success;
}

bool PutLastImageAsImageOnClipboard() {
    if (g_lastImagePath.empty() || GetFileAttributesW(g_lastImagePath.c_str()) == INVALID_FILE_ATTRIBUTES) return false;
    Gdiplus::Bitmap* bmp = Gdiplus::Bitmap::FromFile(g_lastImagePath.c_str(), FALSE);
    if (!bmp || bmp->GetLastStatus() != Gdiplus::Ok) { delete bmp; return false; }
    const int width = static_cast<int>(bmp->GetWidth());
    const int height = static_cast<int>(bmp->GetHeight());
    HBITMAP hbm = nullptr;
    const bool gotHbm = (bmp->GetHBITMAP(Gdiplus::Color(255, 255, 255), &hbm) == Gdiplus::Ok) && hbm;
    delete bmp;
    if (!gotHbm) return false;
    HDC screen = GetDC(nullptr);
    const bool ok = PutBitmapAsImageClipboard(screen, hbm, width, height);
    if (hbm) DeleteObject(hbm);
    ReleaseDC(nullptr, screen);
    return ok;
}

bool PutSelectionOnClipboard(const RECT& screenRect, CopyMode mode) {
    if (!g_captureBitmap) return false;
    const int x = screenRect.left - g_virtualX, y = screenRect.top - g_virtualY;
    const int width = screenRect.right - screenRect.left, height = screenRect.bottom - screenRect.top;
    if (width < 2 || height < 2) return false;
    HDC screen = GetDC(nullptr), src = CreateCompatibleDC(screen);
    HGDIOBJ oldSrc = SelectObject(src, g_captureBitmap);
    HDC crop = CreateCompatibleDC(screen); HBITMAP cropBitmap = CreateCompatibleBitmap(screen, width, height);
    HGDIOBJ oldCrop = SelectObject(crop, cropBitmap);
    BitBlt(crop, 0, 0, width, height, src, x, y, SRCCOPY);
    SelectObject(crop, oldCrop);

    wchar_t tempPath[MAX_PATH]{};
    GetTempPathW(ARRAYSIZE(tempPath), tempPath);
    std::wstring folder = std::wstring(tempPath) + L"截图宝";
    CreateDirectoryW(folder.c_str(), nullptr);
    SYSTEMTIME now{}; GetLocalTime(&now);
    wchar_t fileName[MAX_PATH]{};
    const wchar_t* ext = L"png";
    const wchar_t* mime = L"image/png";
    if (g_settings.imageFormat == FMT_JPG) { ext = L"jpg"; mime = L"image/jpeg"; }
    else if (g_settings.imageFormat == FMT_BMP) { ext = L"bmp"; mime = L"image/bmp"; }
    wsprintfW(fileName, L"%s\\截图_%04u%02u%02u_%02u%02u%02u_%03u.%s", folder.c_str(), now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond, now.wMilliseconds, ext);
    std::wstring imagePath = fileName;

    bool fileSaved = false;
    CLSID saveClsid{};
    if (FindEncoderClsid(mime, saveClsid)) {
        Gdiplus::Bitmap* bmp = Gdiplus::Bitmap::FromHBITMAP(cropBitmap, nullptr);
        if (bmp) {
            fileSaved = (bmp->Save(imagePath.c_str(), &saveClsid, nullptr) == Gdiplus::Ok);
            delete bmp;
        }
    }
    if (fileSaved) g_lastImagePath = imagePath;

    bool success = false;
    if (mode == COPY_FILE && fileSaved) {
        success = PutFilePathOnClipboard(imagePath);
    } else {
        success = PutBitmapAsImageClipboard(screen, cropBitmap, width, height);
    }

    if (cropBitmap) DeleteObject(cropBitmap);
    DeleteDC(crop); SelectObject(src, oldSrc); DeleteDC(src); ReleaseDC(nullptr, screen);
    return success;
}

void FinishSelection(bool cancel, bool forceFile = false) {
    if (g_overlayWindow) { DestroyWindow(g_overlayWindow); g_overlayWindow = nullptr; }
    if (cancel) { if (g_captureBitmap) { DeleteObject(g_captureBitmap); g_captureBitmap = nullptr; } if (g_floatWindow) ShowWindow(g_floatWindow, SW_SHOWNOACTIVATE); return; }
    const CopyMode effectiveMode = forceFile ? COPY_FILE : g_captureMode;
    RECT rect{std::min(g_selectStart.x, g_selectCurrent.x), std::min(g_selectStart.y, g_selectCurrent.y), std::max(g_selectStart.x, g_selectCurrent.x), std::max(g_selectStart.y, g_selectCurrent.y)};
    bool copied = PutSelectionOnClipboard(rect, effectiveMode);
    if (g_captureBitmap) { DeleteObject(g_captureBitmap); g_captureBitmap = nullptr; }
    if (g_floatWindow) ShowWindow(g_floatWindow, SW_SHOWNOACTIVATE);
    if (copied) {
        if (effectiveMode == COPY_FILE) ShowTrayTip(kAppName, L"已复制为文件（可粘贴到本机/远程文件夹）");
        else ShowTrayTip(kAppName, L"已复制为图片（可贴远程微信；贴文件夹请右键转文件）");
    }
}

// 将"黑底 + 半透明截图 + 选区高亮"整帧画到内存位图，再用 UpdateLayeredWindow 一次性提交。
// 分层窗口不会触发常规的 WM_PAINT 混合绘制，所以不能用 BeginPaint/EndPaint；
// 这样窗口从创建到首次显示之间不存在"空白/默认背景色"的中间状态，消除了截图时的闪烁。
void PaintOverlay(HWND hwnd) {
    if (!g_captureBitmap) return;
    HDC screen = GetDC(nullptr);
    HDC memDc = CreateCompatibleDC(screen);
    HBITMAP frame = CreateCompatibleBitmap(screen, g_virtualW, g_virtualH);
    HGDIOBJ oldFrame = SelectObject(memDc, frame);

    HDC source = CreateCompatibleDC(screen);
    HGDIOBJ oldSource = SelectObject(source, g_captureBitmap);

    RECT client{0, 0, g_virtualW, g_virtualH};
    HBRUSH black = CreateSolidBrush(RGB(0, 0, 0));
    FillRect(memDc, &client, black);
    DeleteObject(black);

    BLENDFUNCTION blend{AC_SRC_OVER, 0, 120, 0};
    AlphaBlend(memDc, 0, 0, g_virtualW, g_virtualH, source, 0, 0, g_virtualW, g_virtualH, blend);

    if (g_selecting) {
        RECT r{std::min(g_selectStart.x, g_selectCurrent.x) - g_virtualX, std::min(g_selectStart.y, g_selectCurrent.y) - g_virtualY,
               std::max(g_selectStart.x, g_selectCurrent.x) - g_virtualX, std::max(g_selectStart.y, g_selectCurrent.y) - g_virtualY};
        if (r.right > r.left && r.bottom > r.top) {
            const bool fileHint = (g_captureMode == COPY_FILE) || ((GetKeyState(VK_SHIFT) & 0x8000) != 0);
            BitBlt(memDc, r.left, r.top, r.right - r.left, r.bottom - r.top, source, r.left, r.top, SRCCOPY);
            HPEN pen = CreatePen(PS_SOLID, 2, fileHint ? RGB(0, 168, 98) : RGB(0, 120, 215));
            HGDIOBJ oldPen = SelectObject(memDc, pen);
            HGDIOBJ oldBrush = SelectObject(memDc, GetStockObject(HOLLOW_BRUSH));
            Rectangle(memDc, r.left, r.top, r.right, r.bottom);
            SelectObject(memDc, oldBrush); SelectObject(memDc, oldPen); DeleteObject(pen);

            const wchar_t* tag = fileHint ? L"文件模式（松手贴文件夹）" : L"图片模式（贴微信） | 按住Shift松手=文件";
            HFONT font = CreateFontW(15, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
            HGDIOBJ oldFont = SelectObject(memDc, font);
            SIZE ts{}; GetTextExtentPoint32W(memDc, tag, lstrlenW(tag), &ts);
            const int bx = r.left;
            const int by = (r.top >= ts.cy + 12) ? (r.top - ts.cy - 10) : (r.bottom + 6);
            RECT badge{bx, by, bx + ts.cx + 16, by + ts.cy + 8};
            HBRUSH bg = CreateSolidBrush(fileHint ? RGB(0, 140, 82) : RGB(0, 102, 184));
            FillRect(memDc, &badge, bg);
            DeleteObject(bg);
            SetBkMode(memDc, TRANSPARENT);
            SetTextColor(memDc, RGB(255, 255, 255));
            DrawTextW(memDc, tag, -1, &badge, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(memDc, oldFont); DeleteObject(font);
        }
    }

    SelectObject(source, oldSource); DeleteDC(source);

    POINT srcPoint{0, 0};
    POINT dstPoint{g_virtualX, g_virtualY};
    SIZE size{g_virtualW, g_virtualH};
    BLENDFUNCTION windowBlend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(hwnd, screen, &dstPoint, &size, memDc, &srcPoint, 0, &windowBlend, ULW_OPAQUE);

    SelectObject(memDc, oldFrame); DeleteObject(frame); DeleteDC(memDc);
    ReleaseDC(nullptr, screen);
}

LRESULT CALLBACK OverlayProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_SETCURSOR: SetCursor(LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_CROSS))); return TRUE;
    case WM_KEYDOWN: if (wParam == VK_ESCAPE) { FinishSelection(true); return 0; } break;
    case WM_LBUTTONDOWN: g_selecting = true; g_selectStart = {GET_X_LPARAM(lParam) + g_virtualX, GET_Y_LPARAM(lParam) + g_virtualY}; g_selectCurrent = g_selectStart; SetCapture(hwnd); PaintOverlay(hwnd); return 0;
    case WM_MOUSEMOVE: if (g_selecting) { g_selectCurrent = {GET_X_LPARAM(lParam) + g_virtualX, GET_Y_LPARAM(lParam) + g_virtualY}; PaintOverlay(hwnd); return 0; } break;
    case WM_LBUTTONUP: if (g_selecting) { g_selectCurrent = {GET_X_LPARAM(lParam) + g_virtualX, GET_Y_LPARAM(lParam) + g_virtualY}; const bool forceFile = (GetKeyState(VK_SHIFT) & 0x8000) != 0; g_selecting = false; ReleaseCapture(); FinishSelection(false, forceFile); return 0; } break;
    case WM_DESTROY: return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}
void StartSelection(CopyMode mode) {
    if (g_overlayWindow) return;
    g_captureMode = mode;
    if (g_floatWindow) ShowWindow(g_floatWindow, SW_HIDE);
    g_captureBitmap = CaptureVirtualScreen();
    if (!g_captureBitmap) { if (g_floatWindow) ShowWindow(g_floatWindow, SW_SHOWNOACTIVATE); return; }
    WNDCLASSW wc{}; wc.lpfnWndProc = OverlayProc; wc.hInstance = g_instance; wc.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_CROSS)); wc.hbrBackground = nullptr; wc.lpszClassName = L"kaifa15_overlay_class"; RegisterClassW(&wc);
    // WS_EX_LAYERED：配合 UpdateLayeredWindow，窗口创建后不经过普通 WM_PAINT，
    // 而是直接把准备好的整帧画面交给系统合成，避免出现空白/默认背景色的过渡帧。
    g_overlayWindow = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED, wc.lpszClassName, L"", WS_POPUP, g_virtualX, g_virtualY, g_virtualW, g_virtualH, nullptr, nullptr, g_instance, nullptr);
    if (!g_overlayWindow) { DeleteObject(g_captureBitmap); g_captureBitmap = nullptr; return; }
    // 先把完整画面画好并提交给分层窗口，再显示窗口——这样窗口一出现就是最终效果。
    PaintOverlay(g_overlayWindow);
    ShowWindow(g_overlayWindow, SW_SHOWNA); SetForegroundWindow(g_overlayWindow); SetFocus(g_overlayWindow);
}

LRESULT CALLBACK FloatProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_NCHITTEST: return HTCLIENT;
    case WM_LBUTTONUP: StartSelection(); return 0;
    case WM_RBUTTONUP: ShowTrayMenu(); return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps{}; HDC dc = BeginPaint(hwnd, &ps); RECT rect{}; GetClientRect(hwnd, &rect);
        HBRUSH brush = CreateSolidBrush(RGB(0, 120, 215)); FillRect(dc, &rect, brush); DeleteObject(brush);
        SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255));
        HFONT font = CreateFontW(20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        HGDIOBJ old = SelectObject(dc, font); DrawTextW(dc, L"截", -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE); SelectObject(dc, old); DeleteObject(font);
        EndPaint(hwnd, &ps); return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void UpdateFloatingWindow() {
    if (!g_settings.floating) {
        if (g_floatWindow) { DestroyWindow(g_floatWindow); g_floatWindow = nullptr; }
        return;
    }
    if (!g_floatWindow) {
        WNDCLASSW wc{}; wc.lpfnWndProc = FloatProc; wc.hInstance = g_instance; wc.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_HAND)); wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1); wc.lpszClassName = L"kaifa15_float_class"; RegisterClassW(&wc);
        g_floatWindow = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE, wc.lpszClassName, L"截图", WS_POPUP, 0, 0, 52, 52, nullptr, nullptr, g_instance, nullptr);
    }
    if (!g_floatWindow) return;
    RECT work{}; SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    SetWindowPos(g_floatWindow, HWND_TOPMOST, work.right - 70, work.bottom - 100, 52, 52, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void SetControlFont(HWND control) { SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE); }
void CreateSettingsControls(HWND hwnd) {
    auto label = [&](const wchar_t* text, int x, int y, int w, int h) { HWND c = CreateWindowW(L"STATIC", text, WS_CHILD | WS_VISIBLE, x, y, w, h, hwnd, nullptr, g_instance, nullptr); SetControlFont(c); };
    auto buildHotkeyRow = [&](int y, int idCtrl, int idAlt, int idShift, int idWin, int idKey, UINT mods, UINT vk) {
        HWND ctrl = CreateWindowW(L"BUTTON", L"Ctrl", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 22, y, 62, 24, hwnd, reinterpret_cast<HMENU>(idCtrl), g_instance, nullptr); SetControlFont(ctrl);
        HWND alt = CreateWindowW(L"BUTTON", L"Alt", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 88, y, 62, 24, hwnd, reinterpret_cast<HMENU>(idAlt), g_instance, nullptr); SetControlFont(alt);
        HWND shift = CreateWindowW(L"BUTTON", L"Shift", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 154, y, 70, 24, hwnd, reinterpret_cast<HMENU>(idShift), g_instance, nullptr); SetControlFont(shift);
        HWND win = CreateWindowW(L"BUTTON", L"Win", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 228, y, 62, 24, hwnd, reinterpret_cast<HMENU>(idWin), g_instance, nullptr); SetControlFont(win);
        HWND combo = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | CBS_DROPDOWNLIST, 300, y - 2, 95, 180, hwnd, reinterpret_cast<HMENU>(idKey), g_instance, nullptr); SetControlFont(combo);
        for (const auto& item : kKeys) { int index = static_cast<int>(SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.name))); SendMessageW(combo, CB_SETITEMDATA, index, item.vk); if (item.vk == vk) SendMessageW(combo, CB_SETCURSEL, index, 0); }
        SendMessageW(ctrl, BM_SETCHECK, (mods & MOD_CONTROL) ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(alt, BM_SETCHECK, (mods & MOD_ALT) ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(shift, BM_SETCHECK, (mods & MOD_SHIFT) ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(win, BM_SETCHECK, (mods & MOD_WIN) ? BST_CHECKED : BST_UNCHECKED, 0);
    };
    label(L"图片快捷键（贴本机/远程微信、QQ、文档）", 22, 16, 360, 22);
    buildHotkeyRow(42, ID_SETTINGS_CTRL, ID_SETTINGS_ALT, ID_SETTINGS_SHIFT, ID_SETTINGS_WIN, ID_SETTINGS_KEY, g_settings.modifiers, g_settings.vk);
    label(L"文件快捷键（贴本机/远程桌面、文件夹）", 22, 82, 360, 22);
    buildHotkeyRow(108, ID_SETTINGS_FILE_CTRL, ID_SETTINGS_FILE_ALT, ID_SETTINGS_FILE_SHIFT, ID_SETTINGS_FILE_WIN, ID_SETTINGS_FILE_KEY, g_settings.fileModifiers, g_settings.fileVk);
    label(L"提示：拖选时按住 Shift 松开也可直接复制为文件", 22, 144, 380, 22);
    HWND startup = CreateWindowW(L"BUTTON", L"随 Windows 启动", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 22, 176, 180, 26, hwnd, reinterpret_cast<HMENU>(ID_SETTINGS_STARTUP), g_instance, nullptr); SetControlFont(startup); SendMessageW(startup, BM_SETCHECK, (IsStartupEnabled() || g_settings.startup) ? BST_CHECKED : BST_UNCHECKED, 0);
    HWND floating = CreateWindowW(L"BUTTON", L"显示桌面浮窗", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 22, 206, 180, 26, hwnd, reinterpret_cast<HMENU>(ID_SETTINGS_FLOAT), g_instance, nullptr); SetControlFont(floating); SendMessageW(floating, BM_SETCHECK, g_settings.floating ? BST_CHECKED : BST_UNCHECKED, 0);
    label(L"保存格式", 22, 244, 72, 22);
    HWND fmtCombo = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, 98, 240, 120, 120, hwnd, reinterpret_cast<HMENU>(ID_SETTINGS_FORMAT), g_instance, nullptr); SetControlFont(fmtCombo);
    SendMessageW(fmtCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"PNG (默认)"));
    SendMessageW(fmtCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"JPG"));
    SendMessageW(fmtCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"BMP"));
    SendMessageW(fmtCombo, CB_SETCURSEL, g_settings.imageFormat, 0);
    label(L"托盘右键可将「上次截图」在图片 / 文件间一键互转。", 22, 278, 380, 22);
    HWND save = CreateWindowW(L"BUTTON", L"保存", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 228, 314, 82, 30, hwnd, reinterpret_cast<HMENU>(ID_SETTINGS_SAVE), g_instance, nullptr); SetControlFont(save);
    HWND cancel = CreateWindowW(L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE, 318, 314, 82, 30, hwnd, reinterpret_cast<HMENU>(ID_SETTINGS_CANCEL), g_instance, nullptr); SetControlFont(cancel);
}

void OpenSettings() {
    if (g_settingsWindow) { SetForegroundWindow(g_settingsWindow); return; }
    WNDCLASSW wc{}; wc.lpfnWndProc = [](HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) -> LRESULT {
        switch (msg) {
        case WM_CREATE: CreateSettingsControls(hwnd); return 0;
        case WM_COMMAND:
            if (LOWORD(wParam) == ID_SETTINGS_CANCEL) { DestroyWindow(hwnd); return 0; }
            if (LOWORD(wParam) == ID_SETTINGS_SAVE) {
                AppSettings next = g_settings;
                next.modifiers = 0;
                if (SendDlgItemMessageW(hwnd, ID_SETTINGS_CTRL, BM_GETCHECK, 0, 0) == BST_CHECKED) next.modifiers |= MOD_CONTROL;
                if (SendDlgItemMessageW(hwnd, ID_SETTINGS_ALT, BM_GETCHECK, 0, 0) == BST_CHECKED) next.modifiers |= MOD_ALT;
                if (SendDlgItemMessageW(hwnd, ID_SETTINGS_SHIFT, BM_GETCHECK, 0, 0) == BST_CHECKED) next.modifiers |= MOD_SHIFT;
                if (SendDlgItemMessageW(hwnd, ID_SETTINGS_WIN, BM_GETCHECK, 0, 0) == BST_CHECKED) next.modifiers |= MOD_WIN;
                int index = static_cast<int>(SendDlgItemMessageW(hwnd, ID_SETTINGS_KEY, CB_GETCURSEL, 0, 0));
                if (index >= 0) next.vk = static_cast<UINT>(SendDlgItemMessageW(hwnd, ID_SETTINGS_KEY, CB_GETITEMDATA, index, 0));

                next.fileModifiers = 0;
                if (SendDlgItemMessageW(hwnd, ID_SETTINGS_FILE_CTRL, BM_GETCHECK, 0, 0) == BST_CHECKED) next.fileModifiers |= MOD_CONTROL;
                if (SendDlgItemMessageW(hwnd, ID_SETTINGS_FILE_ALT, BM_GETCHECK, 0, 0) == BST_CHECKED) next.fileModifiers |= MOD_ALT;
                if (SendDlgItemMessageW(hwnd, ID_SETTINGS_FILE_SHIFT, BM_GETCHECK, 0, 0) == BST_CHECKED) next.fileModifiers |= MOD_SHIFT;
                if (SendDlgItemMessageW(hwnd, ID_SETTINGS_FILE_WIN, BM_GETCHECK, 0, 0) == BST_CHECKED) next.fileModifiers |= MOD_WIN;
                int fIndex = static_cast<int>(SendDlgItemMessageW(hwnd, ID_SETTINGS_FILE_KEY, CB_GETCURSEL, 0, 0));
                if (fIndex >= 0) next.fileVk = static_cast<UINT>(SendDlgItemMessageW(hwnd, ID_SETTINGS_FILE_KEY, CB_GETITEMDATA, fIndex, 0));

                next.startup = SendDlgItemMessageW(hwnd, ID_SETTINGS_STARTUP, BM_GETCHECK, 0, 0) == BST_CHECKED;
                next.floating = SendDlgItemMessageW(hwnd, ID_SETTINGS_FLOAT, BM_GETCHECK, 0, 0) == BST_CHECKED;
                int fmtSel = static_cast<int>(SendDlgItemMessageW(hwnd, ID_SETTINGS_FORMAT, CB_GETCURSEL, 0, 0));
                if (fmtSel >= FMT_PNG && fmtSel <= FMT_BMP) next.imageFormat = fmtSel;

                if (next.modifiers == 0 || next.fileModifiers == 0) {
                    MessageBoxW(hwnd, L"请为两组快捷键各自至少选择一个修饰键。", kAppName, MB_OK | MB_ICONINFORMATION);
                    return 0;
                }
                if (next.modifiers == next.fileModifiers && next.vk == next.fileVk) {
                    MessageBoxW(hwnd, L"图片快捷键与文件快捷键不能相同。", kAppName, MB_OK | MB_ICONWARNING);
                    return 0;
                }
                UnregisterHotKey(g_mainWindow, ID_HOTKEY);
                UnregisterHotKey(g_mainWindow, ID_HOTKEY_FILE);
                const bool okImg = RegisterHotKey(g_mainWindow, ID_HOTKEY, next.modifiers, next.vk) != FALSE;
                const bool okFile = RegisterHotKey(g_mainWindow, ID_HOTKEY_FILE, next.fileModifiers, next.fileVk) != FALSE;
                if (!okImg || !okFile) {
                    UnregisterHotKey(g_mainWindow, ID_HOTKEY);
                    UnregisterHotKey(g_mainWindow, ID_HOTKEY_FILE);
                    RegisterHotKey(g_mainWindow, ID_HOTKEY, g_settings.modifiers, g_settings.vk);
                    RegisterHotKey(g_mainWindow, ID_HOTKEY_FILE, g_settings.fileModifiers, g_settings.fileVk);
                    MessageBoxW(hwnd, okImg ? L"文件快捷键注册失败，可能已被其他软件占用。" : L"图片快捷键注册失败，可能已被其他软件占用。", kAppName, MB_OK | MB_ICONWARNING);
                    return 0;
                }
                g_settings = next; SetStartupEnabled(g_settings.startup); SaveSettings(); UpdateFloatingWindow(); DestroyWindow(hwnd); ShowTrayTip(kAppName, L"设置已保存"); return 0;
            }
            break;
        case WM_CLOSE: DestroyWindow(hwnd); return 0;
        case WM_DESTROY: g_settingsWindow = nullptr; EnableWindow(g_mainWindow, TRUE); SetForegroundWindow(g_mainWindow); return 0;
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    };
    wc.hInstance = g_instance; wc.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW)); wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1); wc.lpszClassName = L"kaifa15_settings_class"; RegisterClassW(&wc);
    g_settingsWindow = CreateWindowExW(WS_EX_DLGMODALFRAME, wc.lpszClassName, L"截图宝 设置", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 440, 398, g_mainWindow, nullptr, g_instance, nullptr);
    if (g_settingsWindow) { EnableWindow(g_mainWindow, FALSE); ShowWindow(g_settingsWindow, SW_SHOW); UpdateWindow(g_settingsWindow); }
}

LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_TRAY) { if (lParam == WM_RBUTTONUP) ShowTrayMenu(); else if (lParam == WM_LBUTTONUP) StartSelection(COPY_IMAGE); return 0; }
    switch (msg) {
    case WM_HOTKEY:
        if (wParam == ID_HOTKEY) StartSelection(COPY_IMAGE);
        else if (wParam == ID_HOTKEY_FILE) StartSelection(COPY_FILE);
        return 0;
    case WM_COMMAND:
        if (LOWORD(wParam) == ID_TRAY_SETTINGS) OpenSettings();
        else if (LOWORD(wParam) == ID_TRAY_EXIT) DestroyWindow(hwnd);
        return 0;
    case WM_CLOSE: DestroyWindow(hwnd); return 0;
    case WM_DESTROY:
        UnregisterHotKey(hwnd, ID_HOTKEY);
        UnregisterHotKey(hwnd, ID_HOTKEY_FILE);
        RemoveTrayIcon();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    SetProcessDPIAware(); HANDLE mutex = CreateMutexW(nullptr, TRUE, kMutexName);
    DWORD mutexError = GetLastError();
    if (!mutex || mutexError == ERROR_ALREADY_EXISTS) { if (mutex) CloseHandle(mutex); return 0; }
    g_instance = instance;
    Gdiplus::GdiplusStartupInput gdiplusStartupInput;
    ULONG_PTR gdiplusToken = 0;
    Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, nullptr);
    LoadSettings(); g_settings.startup = IsStartupEnabled();
    WNDCLASSW wc{}; wc.lpfnWndProc = MainWndProc; wc.hInstance = instance; wc.lpszClassName = L"kaifa15_main_class"; RegisterClassW(&wc);
    g_mainWindow = CreateWindowW(wc.lpszClassName, kAppName, 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, instance, nullptr);
    if (!g_mainWindow) { if (gdiplusToken) Gdiplus::GdiplusShutdown(gdiplusToken); CloseHandle(mutex); return 1; }
    const bool hotkeyRegistered = RegisterHotKey(g_mainWindow, ID_HOTKEY, g_settings.modifiers, g_settings.vk) != FALSE;
    const bool fileHotkeyRegistered = RegisterHotKey(g_mainWindow, ID_HOTKEY_FILE, g_settings.fileModifiers, g_settings.fileVk) != FALSE;
    AddTrayIcon(); UpdateFloatingWindow();
    std::wstring tip;
    if (hotkeyRegistered && fileHotkeyRegistered) {
        tip = L"已运行：" + ShortcutText(g_settings) + L" 截图片，" + FileShortcutText(g_settings) + L" 截文件";
    } else if (hotkeyRegistered) {
        tip = L"已运行：" + ShortcutText(g_settings) + L" 截图片（文件快捷键被占用，请在设置中修改）";
    } else {
        tip = L"已运行，默认快捷键被占用，请在设置中修改";
    }
    ShowTrayTip(kAppName, tip.c_str());
    MSG message{}; while (GetMessageW(&message, nullptr, 0, 0) > 0) { TranslateMessage(&message); DispatchMessageW(&message); }
    if (gdiplusToken) Gdiplus::GdiplusShutdown(gdiplusToken);
    CloseHandle(mutex); return static_cast<int>(message.wParam);
}
