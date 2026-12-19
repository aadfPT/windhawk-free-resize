// ==WindhawkMod==
// @id              free-resize
// @name            Free Window Resize
// @description     Makes fixed-size windows freely resizable and lifts their minimum and maximum size limits
// @version         0.2.0
// @author          aadf
// @include         *
// @exclude         explorer.exe
// @exclude         dwm.exe
// @exclude         csrss.exe
// @exclude         winlogon.exe
// @exclude         LogonUI.exe
// @exclude         TextInputHost.exe
// @exclude         ShellExperienceHost.exe
// @exclude         StartMenuExperienceHost.exe
// @exclude         SearchHost.exe
// @exclude         windhawk.exe
// @compilerOptions -lcomctl32 -luser32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Free Window Resize

Lets you drag the edges of windows that normally cannot be resized, and removes the
minimum and maximum size an application imposes on its own windows. Made for Stremio,
works for every program by default.

## Leave a program out
Open the mod's **Settings** and add the program's `.exe` name (for example `game.exe`)
to **Excluded programs**. Saving applies it immediately. Core Windows shell processes
are already excluded.

## What it does
- Adds the sizing border to top-level windows that lack it.
- Keeps the sizing border when the program tries to remove it later.
- Replaces the program's minimum and maximum window size with the system limits.

## Settings
- **Lift size limits**: ignore the minimum and maximum size the program asks for.
- **Include borderless windows**: also make large windows without a title bar resizable.
  They get a thin sizing border.

## Limits
Programs that draw their own frame or enforce size inside their own code (not through
Windows) may still refuse some sizes.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- liftSizeLimits: true
  $name: Lift size limits
  $description: Ignore the minimum and maximum window size the program asks for.
- includeBorderless: true
  $name: Include borderless windows
  $description: Also make large windows without a title bar resizable.
- excludedProcesses: [""]
  $name: Excluded programs
  $description: Executable names the mod must leave alone, such as game.exe.
*/
// ==/WindhawkModSettings==

#include <windhawk_utils.h>

#include <atomic>

constexpr wchar_t kTrackedProperty[] = L"FreeResize.Tracked";
constexpr int kMinBorderlessWidth = 200;
constexpr int kMinBorderlessHeight = 150;

std::atomic<bool> g_liftSizeLimits{true};
std::atomic<bool> g_includeBorderless{true};

void LoadSettings() {
    g_liftSizeLimits = Wh_GetIntSetting(L"liftSizeLimits") != 0;
    g_includeBorderless = Wh_GetIntSetting(L"includeBorderless") != 0;
}

bool IsResizableCandidate(DWORD style, DWORD exStyle, HWND parent, int width, int height) {
    if ((style & WS_CHILD) || parent || (exStyle & WS_EX_TOOLWINDOW)) {
        return false;
    }
    if ((style & WS_CAPTION) == WS_CAPTION) {
        return true;
    }
    return g_includeBorderless && (style & WS_POPUP) && width >= kMinBorderlessWidth &&
           height >= kMinBorderlessHeight;
}

LRESULT CALLBACK FreeResizeSubclass(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam,
                                    DWORD_PTR) {
    if (msg == WM_GETMINMAXINFO && g_liftSizeLimits) {
        LRESULT result = DefSubclassProc(hWnd, msg, wParam, lParam);
        auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
        info->ptMinTrackSize = {GetSystemMetrics(SM_CXMINTRACK), GetSystemMetrics(SM_CYMINTRACK)};
        info->ptMaxTrackSize = {GetSystemMetrics(SM_CXMAXTRACK), GetSystemMetrics(SM_CYMAXTRACK)};
        return result;
    }
    if (msg == WM_NCDESTROY) {
        RemovePropW(hWnd, kTrackedProperty);
    }
    return DefSubclassProc(hWnd, msg, wParam, lParam);
}

void Track(HWND hWnd) {
    SetPropW(hWnd, kTrackedProperty, reinterpret_cast<HANDLE>(1));
    WindhawkUtils::SetWindowSubclassFromAnyThread(hWnd, FreeResizeSubclass, 0);
}

bool IsTracked(HWND hWnd) {
    return GetPropW(hWnd, kTrackedProperty) != nullptr;
}

using CreateWindowExW_t = decltype(&CreateWindowExW);
CreateWindowExW_t CreateWindowExW_Original;
HWND WINAPI CreateWindowExW_Hook(DWORD exStyle, LPCWSTR className, LPCWSTR windowName, DWORD style,
                                 int x, int y, int width, int height, HWND parent, HMENU menu,
                                 HINSTANCE instance, LPVOID param) {
    bool candidate = IsResizableCandidate(style, exStyle, parent, width, height);
    if (candidate) {
        style |= WS_THICKFRAME;
    }
    HWND hWnd = CreateWindowExW_Original(exStyle, className, windowName, style, x, y, width, height,
                                         parent, menu, instance, param);
    if (hWnd && candidate) {
        Track(hWnd);
    }
    return hWnd;
}

using SetWindowLongW_t = decltype(&SetWindowLongW);
SetWindowLongW_t SetWindowLongW_Original;
LONG WINAPI SetWindowLongW_Hook(HWND hWnd, int index, LONG value) {
    if (index == GWL_STYLE && IsTracked(hWnd)) {
        value |= WS_THICKFRAME;
    }
    return SetWindowLongW_Original(hWnd, index, value);
}

#ifdef _WIN64
using SetWindowLongPtrW_t = decltype(&SetWindowLongPtrW);
SetWindowLongPtrW_t SetWindowLongPtrW_Original;
LONG_PTR WINAPI SetWindowLongPtrW_Hook(HWND hWnd, int index, LONG_PTR value) {
    if (index == GWL_STYLE && IsTracked(hWnd)) {
        value |= WS_THICKFRAME;
    }
    return SetWindowLongPtrW_Original(hWnd, index, value);
}
#endif

BOOL CALLBACK AdoptExistingWindow(HWND hWnd, LPARAM) {
    DWORD processId = 0;
    GetWindowThreadProcessId(hWnd, &processId);
    if (processId != GetCurrentProcessId() || IsTracked(hWnd)) {
        return TRUE;
    }
    RECT rect;
    GetWindowRect(hWnd, &rect);
    LONG_PTR style = GetWindowLongPtrW(hWnd, GWL_STYLE);
    LONG_PTR exStyle = GetWindowLongPtrW(hWnd, GWL_EXSTYLE);
    if (!IsResizableCandidate(static_cast<DWORD>(style), static_cast<DWORD>(exStyle),
                              GetParent(hWnd), rect.right - rect.left, rect.bottom - rect.top)) {
        return TRUE;
    }
    Track(hWnd);
    SetWindowLongPtrW(hWnd, GWL_STYLE, style | WS_THICKFRAME);
    SetWindowPos(hWnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    return TRUE;
}

BOOL CALLBACK ReleaseTrackedWindow(HWND hWnd, LPARAM) {
    if (IsTracked(hWnd)) {
        WindhawkUtils::RemoveWindowSubclassFromAnyThread(hWnd, FreeResizeSubclass);
        RemovePropW(hWnd, kTrackedProperty);
    }
    return TRUE;
}

bool IsCurrentProcessExcluded() {
    wchar_t path[MAX_PATH];
    if (!GetModuleFileNameW(nullptr, path, MAX_PATH)) {
        return false;
    }
    const wchar_t* name = wcsrchr(path, L'\\');
    name = name ? name + 1 : path;
    for (int i = 0;; i++) {
        PCWSTR entry = Wh_GetStringSetting(L"excludedProcesses[%d]", i);
        bool end = !*entry;
        bool match = !end && _wcsicmp(entry, name) == 0;
        Wh_FreeStringSetting(entry);
        if (end || match) {
            return match;
        }
    }
}

BOOL Wh_ModInit() {
    if (IsCurrentProcessExcluded()) {
        return FALSE;
    }
    LoadSettings();
    Wh_SetFunctionHook(reinterpret_cast<void*>(CreateWindowExW),
                       reinterpret_cast<void*>(CreateWindowExW_Hook),
                       reinterpret_cast<void**>(&CreateWindowExW_Original));
    Wh_SetFunctionHook(reinterpret_cast<void*>(SetWindowLongW),
                       reinterpret_cast<void*>(SetWindowLongW_Hook),
                       reinterpret_cast<void**>(&SetWindowLongW_Original));
#ifdef _WIN64
    Wh_SetFunctionHook(reinterpret_cast<void*>(SetWindowLongPtrW),
                       reinterpret_cast<void*>(SetWindowLongPtrW_Hook),
                       reinterpret_cast<void**>(&SetWindowLongPtrW_Original));
#endif
    return TRUE;
}

void Wh_ModAfterInit() {
    EnumWindows(AdoptExistingWindow, 0);
}

void Wh_ModBeforeUninit() {
    EnumWindows(ReleaseTrackedWindow, 0);
}

BOOL Wh_ModSettingsChanged(BOOL* bReload) {
    *bReload = TRUE;
    return TRUE;
}
