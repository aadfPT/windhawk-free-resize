#define WH_MOD_ID L"free-resize"
#define WH_MOD_VERSION L"test"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>

std::map<std::wstring, int> g_intSettings;

extern "C" {
int InternalWh_GetIntSetting(void*, PCWSTR name, va_list) { return g_intSettings[name]; }
PCWSTR InternalWh_GetStringSetting(void*, PCWSTR, va_list) { return static_cast<PCWSTR>(calloc(1, sizeof(wchar_t))); }
void InternalWh_FreeStringSetting(void*, PCWSTR string) { free(const_cast<PWSTR>(string)); }
BOOL InternalWh_IsLogEnabled(void*) { return FALSE; }
void InternalWh_Log(void*, PCWSTR, va_list) {}
BOOL InternalWh_SetFunctionHook(void*, void*, void*, void**) { return TRUE; }
BOOL InternalWh_HookSymbols(void*, HMODULE, const WH_SYMBOL_HOOK*, size_t, const WH_HOOK_SYMBOLS_OPTIONS*) { return TRUE; }
}

#include "../free-resize.wh.cpp"

int g_failures = 0;

void Expect(bool condition, const char* description) {
    if (!condition) {
        g_failures++;
        printf("FAIL: %s\n", description);
    }
}

void ResetSettings() {
    g_settings.liftSizeLimits = true;
    g_settings.includeBorderless = false;
    g_settings.minimumWidth = 240;
    g_settings.minimumHeight = 160;
}

bool ReloadRequested(std::map<std::wstring, int> settings) {
    g_intSettings = settings;
    BOOL reload = FALSE;
    Wh_ModSettingsChanged(&reload);
    return reload;
}

void TestSettingsChange() {
    ResetSettings();
    Expect(!ReloadRequested({{L"minimumWidth", 300}}), "size settings apply without a reload");
    Expect(g_settings.minimumWidth == 300, "size settings are read live");
    Expect(ReloadRequested({{L"includeBorderless", 1}}), "the borderless setting reloads the mod");
    ResetSettings();
}

void TestCandidateRules() {
    ResetSettings();
    Expect(IsResizableCandidate(WS_OVERLAPPEDWINDOW, 0, nullptr, 800, 600), "captioned top-level window is a candidate");
    Expect(!IsResizableCandidate(WS_CAPTION | WS_CHILD, 0, nullptr, 800, 600), "child window is not a candidate");
    Expect(!IsResizableCandidate(WS_OVERLAPPEDWINDOW, 0, reinterpret_cast<HWND>(1), 800, 600), "owned window is not a candidate");
    Expect(!IsResizableCandidate(WS_OVERLAPPEDWINDOW, WS_EX_TOOLWINDOW, nullptr, 800, 600), "tool window is not a candidate");
    Expect(!IsResizableCandidate(WS_POPUP, 0, nullptr, 800, 600), "borderless popup is skipped by default");
    Expect(!IsResizableCandidate(WS_POPUP | WS_DLGFRAME, 0, nullptr, 800, 600), "popup with only a dialog frame has no title bar");
    Expect(!IsResizableCandidate(WS_POPUP | WS_BORDER, 0, nullptr, 800, 600), "popup with only a thin border has no title bar");
    g_settings.includeBorderless = true;
    Expect(IsResizableCandidate(WS_POPUP, 0, nullptr, 800, 600), "large borderless popup is a candidate when enabled");
    Expect(!IsResizableCandidate(WS_POPUP, 0, nullptr, 100, 80), "small borderless popup is skipped");
}

void TestStyleAfterCreation() {
    ResetSettings();
    Expect(HasCaption(StyleAfterCreation(WS_SYSMENU)), "overlapped window gets a caption from the system");
    Expect(IsResizableCandidate(StyleAfterCreation(WS_SYSMENU | WS_MINIMIZEBOX), 0, nullptr, 800, 600), "overlapped window without explicit caption is a candidate");
    Expect(StyleAfterCreation(WS_POPUP) == WS_POPUP, "popup keeps its style");
    Expect(StyleAfterCreation(WS_CHILD) == WS_CHILD, "child keeps its style");
    Expect(FrameOriginForStyle(WS_SYSMENU) == FrameOrigin::AddedByMod, "frame origin comes from the requested style");
}

void TestKeepThickFrame() {
    ResetSettings();
    DWORD fixedWindow = WS_CAPTION | WS_SYSMENU;
    DWORD fullscreen = WS_POPUP | WS_VISIBLE;
    Expect(ShouldKeepThickFrame(WS_OVERLAPPEDWINDOW, fixedWindow), "frame is kept when a captioned window stays captioned");
    Expect(!ShouldKeepThickFrame(WS_OVERLAPPEDWINDOW, fullscreen), "frame is dropped when entering fullscreen");
    Expect(!ShouldKeepThickFrame(fullscreen, fullscreen | WS_CLIPCHILDREN), "frame is not added while fullscreen");
    Expect(ShouldKeepThickFrame(fullscreen, fixedWindow), "frame returns when leaving fullscreen");
    Expect(!ShouldKeepThickFrame(WS_OVERLAPPEDWINDOW, WS_CHILD | WS_CAPTION), "frame is not forced on a window becoming a child");
    g_settings.includeBorderless = true;
    Expect(ShouldKeepThickFrame(WS_POPUP | WS_THICKFRAME, WS_POPUP), "borderless window keeps its frame when enabled");
    Expect(!ShouldKeepThickFrame(WS_OVERLAPPEDWINDOW, fullscreen), "entering fullscreen still drops the frame when borderless is enabled");
}

void TestCallsInProgress() {
    {
        CallInProgress outer;
        CallInProgress nested;
        Expect(g_callsInProgress == 2, "nested calls are counted");
    }
    Expect(g_callsInProgress == 0, "finished calls are released");
    WaitForCallsInProgress();
}

void TestMinimumTrackSize() {
    ResetSettings();
    POINT atDefaultDpi = MinimumTrackSize(96);
    Expect(atDefaultDpi.x >= 240 && atDefaultDpi.y >= 160, "minimum honours the configured floor at 96 dpi");
    POINT atDoubleDpi = MinimumTrackSize(192);
    Expect(atDoubleDpi.x >= 480 && atDoubleDpi.y >= 320, "minimum scales with dpi");
    g_settings.minimumWidth = 0;
    g_settings.minimumHeight = 0;
    POINT systemOnly = MinimumTrackSize(96);
    Expect(systemOnly.x == GetSystemMetricsForDpi(SM_CXMINTRACK, 96) && systemOnly.y == GetSystemMetricsForDpi(SM_CYMINTRACK, 96), "system minimum applies when the floor is zero");
    Expect(MinimumTrackLength(-500, 96, 136, 2000) == 136, "negative floor falls back to the system minimum");
    Expect(MinimumTrackLength(240, 192, 136, 2000) == 480, "floor scales with dpi");
    Expect(MinimumTrackLength(100000, 96, 136, 2000) == 2000, "floor never exceeds the system maximum");
    Expect(MinimumTrackLength(INT_MAX, 192, 136, 2000) == 136, "overflowing floor falls back to the system minimum");
    g_settings.minimumWidth = INT_MAX;
    g_settings.minimumHeight = 100000;
    POINT oversized = MinimumTrackSize(96);
    POINT maximum = MaximumTrackSize();
    Expect(oversized.x <= maximum.x && oversized.y <= maximum.y, "minimum never exceeds the maximum");
}

void TestMaximumTolerance() {
    LONG size = 1040, position = 100;
    RestoreDefaultMaximum(1080, -8, 80, size, position);
    Expect(size == 1040 && position == 100, "a trim within the tolerance is kept");
    size = 980;
    RestoreDefaultMaximum(1080, -8, 80, size, position);
    Expect(size == 1080 && position == -8, "a trim beyond the tolerance is restored");
}

void TestFrameOrigin() {
    Expect(FrameOriginForStyle(WS_CAPTION) == FrameOrigin::AddedByMod, "missing frame is recorded as added");
    Expect(FrameOriginForStyle(WS_OVERLAPPEDWINDOW) == FrameOrigin::AlreadyPresent, "existing frame is recorded as present");
}

POINT g_programMinimum{};
POINT g_programMaximum{};
POINT g_programMaxTrack{};
bool g_rewriteStyleWhileCreating = false;

LRESULT CALLBACK MinimumSettingWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_CREATE && g_rewriteStyleWhileCreating) {
        LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
        SetWindowLongPtrW(window, GWL_STYLE, StyleWithFreeResize(window, GWL_STYLE, style));
    }
    if (message == WM_GETMINMAXINFO) {
        auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
        info->ptMinTrackSize = g_programMinimum;
        if (g_programMaxTrack.x) {
            info->ptMaxTrackSize = g_programMaxTrack;
        }
        if (g_programMaximum.x) {
            info->ptMaxSize = g_programMaximum;
            info->ptMaxPosition = {100, 100};
        }
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

constexpr wchar_t kTestWindowClass[] = L"FreeResizeTestWindow";

void RegisterTestWindowClass() {
    WNDCLASSW windowClass{};
    windowClass.lpfnWndProc = MinimumSettingWindowProc;
    windowClass.hInstance = GetModuleHandleW(nullptr);
    windowClass.lpszClassName = kTestWindowClass;
    RegisterClassW(&windowClass);
}

HWND CreateThroughHook(DWORD exStyle, DWORD style, int width, int height) {
    return CreateWindowWithFreeResize(exStyle, style, width, height, nullptr, [&](DWORD finalStyle) {
        return CreateWindowExW(exStyle, kTestWindowClass, L"", finalStyle, 0, 0, width, height, nullptr,
                               nullptr, GetModuleHandleW(nullptr), nullptr);
    });
}

HWND CreateHiddenWindow(DWORD style, DWORD exStyle = 0) {
    return CreateThroughHook(exStyle, style, 400, 300);
}

POINT MinimumSeenThroughSubclass(HWND window, POINT programMinimum) {
    g_programMinimum = programMinimum;
    MINMAXINFO info{};
    SendMessageW(window, WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&info));
    return info.ptMinTrackSize;
}

bool HasFreeResizeSubclass(HWND window) {
    constexpr LONG kHugeMinimum = 50000;
    return MinimumSeenThroughSubclass(window, {kHugeMinimum, kHugeMinimum}).x != kHugeMinimum;
}

bool IsFullyReleased(HWND window) {
    return !IsTracked(window) && !HasFreeResizeSubclass(window) &&
           !(GetWindowLongPtrW(window, GWL_STYLE) & WS_THICKFRAME);
}

void TestReleaseReachesEveryTrackedWindow() {
    ResetSettings();
    HWND host = CreateHiddenWindow(WS_POPUP);
    HWND topLevel = CreateHiddenWindow(WS_CAPTION | WS_SYSMENU);
    HWND reparented = CreateHiddenWindow(WS_CAPTION | WS_SYSMENU);
    HWND messageOnly = CreateHiddenWindow(WS_CAPTION | WS_SYSMENU);
    Expect(IsTracked(reparented) && HasFreeResizeSubclass(reparented) &&
               (GetWindowLongPtrW(reparented, GWL_STYLE) & WS_THICKFRAME),
           "created captioned window is tracked, subclassed and framed");
    Expect(!IsTracked(host), "borderless host is not tracked");
    SetParent(reparented, host);
    SetParent(messageOnly, HWND_MESSAGE);
    ReleaseTrackedWindows();
    Expect(IsFullyReleased(topLevel), "release reaches a top-level window");
    Expect(IsFullyReleased(reparented), "release reaches a window moved under another window");
    Expect(IsFullyReleased(messageOnly), "release reaches a window made message-only");
    for (HWND window : {messageOnly, reparented, topLevel, host}) {
        DestroyWindow(window);
    }
}

void TestMinimumIsOnlyLowered() {
    ResetSettings();
    HWND window = CreateHiddenWindow(WS_CAPTION | WS_SYSMENU);
    POINT floor = MinimumTrackSize(GetDpiForWindow(window));
    POINT lowered = MinimumSeenThroughSubclass(window, {1000, 800});
    Expect(lowered.x == floor.x && lowered.y == floor.y, "a large program minimum is lowered to the floor");
    POINT kept = MinimumSeenThroughSubclass(window, {100, 50});
    Expect(kept.x == 100 && kept.y == 50, "a program minimum below the floor is kept");
    ReleaseTrackedWindows();
    DestroyWindow(window);
}

LONG_PTR RequestStyle(HWND window, LONG_PTR style) {
    return StyleWithFreeResize(window, GWL_STYLE, style);
}

void TestAddedFrameIsDropped() {
    ResetSettings();
    HWND window = CreateHiddenWindow(WS_CAPTION | WS_SYSMENU);
    LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
    Expect(!(RequestStyle(window, style & ~static_cast<LONG_PTR>(WS_CAPTION)) & WS_THICKFRAME), "added frame goes when only the title bar is stripped");
    Expect(!(RequestStyle(window, style | WS_CHILD) & WS_THICKFRAME), "added frame goes when the window becomes a child");
    SetWindowLongPtrW(window, GWL_STYLE, WS_POPUP);
    AddMissingThickFrame(window);
    Expect(!(GetWindowLongPtrW(window, GWL_STYLE) & WS_THICKFRAME), "adoption does not frame a window that just lost its title bar");
    ReleaseTrackedWindows();
    DestroyWindow(window);

    HWND framed = CreateHiddenWindow(WS_OVERLAPPEDWINDOW);
    LONG_PTR own = GetWindowLongPtrW(framed, GWL_STYLE) & ~static_cast<LONG_PTR>(WS_CAPTION);
    Expect(RequestStyle(framed, own) & WS_THICKFRAME, "a program's own frame is left alone");
    ReleaseTrackedWindows();
    DestroyWindow(framed);
}

bool HasThickFrame(HWND window) {
    return (GetWindowLongPtrW(window, GWL_STYLE) & WS_THICKFRAME) != 0;
}

void ApplyStyle(HWND window, LONG_PTR style) {
    SetWindowLongPtrW(window, GWL_STYLE, RequestStyle(window, style));
}

HWND CreateUnhookedWindow(DWORD style) {
    return CreateWindowExW(0, kTestWindowClass, L"", style, 0, 0, 400, 300, nullptr, nullptr,
                           GetModuleHandleW(nullptr), nullptr);
}

void TestFrameOriginFollowsTheProgram() {
    ResetSettings();
    HWND made = CreateHiddenWindow(WS_CAPTION | WS_SYSMENU);
    ApplyStyle(made, WS_OVERLAPPEDWINDOW);
    HWND fixed = CreateHiddenWindow(WS_OVERLAPPEDWINDOW);
    ApplyStyle(fixed, WS_CAPTION | WS_SYSMENU);
    HWND toggled = CreateHiddenWindow(WS_CAPTION | WS_SYSMENU);
    LONG_PTR saved = GetWindowLongPtrW(toggled, GWL_STYLE);
    ApplyStyle(toggled, saved & ~static_cast<LONG_PTR>(WS_CAPTION));
    ApplyStyle(toggled, saved);
    HWND native = CreateHiddenWindow(WS_CAPTION | WS_THICKFRAME);
    LONG_PTR nativeSaved = GetWindowLongPtrW(native, GWL_STYLE);
    ApplyStyle(native, nativeSaved & ~static_cast<LONG_PTR>(WS_OVERLAPPEDWINDOW));
    ApplyStyle(native, nativeSaved);
    ReleaseTrackedWindows();
    Expect(HasThickFrame(made), "a window the program made resizable stays resizable after release");
    Expect(!HasThickFrame(fixed), "a window the program made fixed is fixed after release");
    Expect(!HasThickFrame(toggled), "a fullscreen round trip keeps the frame marked as added");
    Expect(HasThickFrame(native), "a fullscreen round trip keeps a native frame");
    for (HWND window : {made, fixed, toggled, native}) {
        DestroyWindow(window);
    }
}

void TestMaximizedSizeIsRestored() {
    ResetSettings();
    HWND window = CreateHiddenWindow(WS_CAPTION | WS_SYSMENU);
    auto maximized = [window](POINT programMaximum) {
        g_programMaximum = programMaximum;
        MINMAXINFO info{};
        info.ptMaxSize = {1936, 1048};
        info.ptMaxPosition = {-8, -8};
        SendMessageW(window, WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&info));
        g_programMaximum = {};
        return info;
    };
    MINMAXINFO limited = maximized({640, 480});
    Expect(limited.ptMaxSize.x == 1936 && limited.ptMaxSize.y == 1048 && limited.ptMaxPosition.x == -8 && limited.ptMaxPosition.y == -8, "a small maximized size is restored to the default");
    MINMAXINFO nearly = maximized({1936, 1046});
    Expect(nearly.ptMaxSize.y == 1046 && nearly.ptMaxPosition.y == 100, "a maximized size just short of the default is kept");
    ReleaseTrackedWindows();
    DestroyWindow(window);
}

void TestMaximumTrackSizeIsOnlyRaised() {
    ResetSettings();
    HWND window = CreateHiddenWindow(WS_CAPTION | WS_SYSMENU);
    auto maximumSeen = [window](POINT program) {
        g_programMaxTrack = program;
        MINMAXINFO info{};
        SendMessageW(window, WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&info));
        g_programMaxTrack = {};
        return info.ptMaxTrackSize;
    };
    POINT huge = maximumSeen({50000, 50000});
    Expect(huge.x == 50000 && huge.y == 50000, "a larger program maximum is kept");
    POINT small = maximumSeen({300, 300});
    Expect(small.x == MaximumTrackSize().x && small.y == MaximumTrackSize().y, "a small program maximum is raised");
    ReleaseTrackedWindows();
    DestroyWindow(window);
}

void TestStyleRewrittenWhileCreating() {
    ResetSettings();
    g_programMinimum = {};
    g_rewriteStyleWhileCreating = true;
    HWND window = CreateHiddenWindow(WS_CAPTION | WS_SYSMENU);
    g_rewriteStyleWhileCreating = false;
    Expect(FrameOriginOf(window) == FrameOrigin::AddedByMod, "a style rewrite during creation keeps the frame marked as added");
    ReleaseTrackedWindows();
    Expect(!HasThickFrame(window), "the added frame goes after a style rewrite during creation");
    DestroyWindow(window);
}

void TestLaterCaptionAndAdoption() {
    ResetSettings();
    HWND later = CreateHiddenWindow(WS_POPUP);
    ApplyStyle(later, WS_CAPTION | WS_SYSMENU);
    Expect(IsTracked(later) && HasThickFrame(later) && HasFreeResizeSubclass(later), "a title bar added later is picked up");
    HWND open = CreateUnhookedWindow(WS_CAPTION | WS_SYSMENU);
    AdoptExistingWindow(open, 0);
    Expect(IsTracked(open) && HasThickFrame(open) && HasFreeResizeSubclass(open), "an already open window is adopted");
    ReleaseTrackedWindows();
    Expect(IsFullyReleased(later) && IsFullyReleased(open), "later and adopted windows are released");
    DestroyWindow(later);
    DestroyWindow(open);
}

void TestHiddenPlaceholders() {
    g_programMinimum = {};
    ResetSettings();
    Expect(!IsHiddenPlaceholder(0, CW_USEDEFAULT, CW_USEDEFAULT, {136, 39}), "default sizes are not placeholders");
    HWND created = CreateThroughHook(0, 0, 0, 0);
    Expect(!IsTracked(created) && !HasThickFrame(created), "a hidden empty window is skipped at creation");
    AdoptExistingWindow(created, 0);
    Expect(!IsTracked(created), "a hidden empty window is not adopted");
    ReleaseTrackedWindows();
    DestroyWindow(created);
}

void TestBorderlessCreation() {
    ResetSettings();
    g_settings.includeBorderless = true;
    HWND popup = CreateHiddenWindow(WS_POPUP);
    HWND overlay = CreateHiddenWindow(WS_POPUP, WS_EX_LAYERED);
    Expect(HasThickFrame(popup), "a large borderless popup is framed when enabled");
    Expect(!IsTracked(overlay) && !HasThickFrame(overlay), "an overlay popup is left alone");
    ReleaseTrackedWindows();
    DestroyWindow(popup);
    DestroyWindow(overlay);
}

size_t TrackedWindowCount() {
    AcquireSRWLockShared(&g_trackedWindowsLock);
    size_t count = g_trackedWindows.size();
    ReleaseSRWLockShared(&g_trackedWindowsLock);
    return count;
}

void TestTrackedWindowSet() {
    ResetSettings();
    size_t before = TrackedWindowCount();
    HWND destroyed = CreateHiddenWindow(WS_CAPTION | WS_SYSMENU);
    Expect(TrackedWindowCount() == before + 1, "a tracked window joins the set");
    DestroyWindow(destroyed);
    Expect(TrackedWindowCount() == before, "a destroyed window leaves the set");
    HWND released = CreateHiddenWindow(WS_CAPTION | WS_SYSMENU);
    ReleaseTrackedWindows();
    Expect(TrackedWindowCount() == 0 && IsFullyReleased(released), "release empties the set");
    ReleaseTrackedWindows();
    Expect(IsFullyReleased(released), "a second release does nothing");
    DestroyWindow(released);
}

struct WindowThread {
    HANDLE created = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    HWND windows[2]{};
};

DWORD WINAPI CreateWindowsAndPump(LPVOID parameter) {
    auto* thread = static_cast<WindowThread*>(parameter);
    for (HWND& window : thread->windows) {
        window = CreateHiddenWindow(WS_CAPTION | WS_SYSMENU);
    }
    MSG message;
    PeekMessageW(&message, nullptr, 0, 0, PM_NOREMOVE);
    SetEvent(thread->created);
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        DispatchMessageW(&message);
    }
    for (HWND window : thread->windows) {
        DestroyWindow(window);
    }
    return 0;
}

void TestReleaseFromAnotherThread() {
    ResetSettings();
    WindowThread thread;
    DWORD threadId = 0;
    HANDLE handle = CreateThread(nullptr, 0, CreateWindowsAndPump, &thread, 0, &threadId);
    WaitForSingleObject(thread.created, INFINITE);
    Expect(IsTracked(thread.windows[0]) && IsTracked(thread.windows[1]), "windows of another thread are tracked");
    ReleaseTrackedWindows();
    Expect(IsFullyReleased(thread.windows[0]) && IsFullyReleased(thread.windows[1]), "windows of another thread are released");
    PostThreadMessageW(threadId, WM_QUIT, 0, 0);
    WaitForSingleObject(handle, INFINITE);
    CloseHandle(handle);
    CloseHandle(thread.created);
}

void TestSyscallStubCheck() {
    const BYTE wow64[] = {0xB8, 0x6F, 0x10, 0x00, 0x00, 0xBA, 0x40, 0x70, 0x88, 0x75, 0xFF, 0xD2, 0xC2, 0x44, 0x00, 0x90};
    BYTE fewerArguments[sizeof(wow64)];
    memcpy(fewerArguments, wow64, sizeof(wow64));
    fewerArguments[13] = 0x40;
    BYTE hooked[sizeof(wow64)] = {0xE9};
    Expect(IsWow64StubPoppingSeventeenArguments(wow64), "a WoW64 stub popping 17 arguments is accepted");
    Expect(!IsWow64StubPoppingSeventeenArguments(fewerArguments), "a stub popping another count is rejected");
    Expect(!IsWow64StubPoppingSeventeenArguments(hooked), "an already patched stub is rejected");
    Expect(FindNtUserCreateWindowEx() != nullptr, "this system's NtUserCreateWindowEx is hooked");
}

void** ImportSlot(HMODULE module, void* function) {
    auto* base = reinterpret_cast<BYTE*>(module);
    auto* headers = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const IMAGE_DATA_DIRECTORY& table = headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IAT];
    auto** slots = reinterpret_cast<void**>(base + table.VirtualAddress);
    for (size_t i = 0; i < table.Size / sizeof(void*); i++) {
        if (slots[i] == function) {
            return &slots[i];
        }
    }
    return nullptr;
}

void* SwapImport(void** slot, void* value) {
    DWORD protection = 0;
    VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &protection);
    void* previous = *slot;
    *slot = value;
    VirtualProtect(slot, sizeof(void*), protection, &protection);
    return previous;
}

INT_PTR CALLBACK TestDialogProc(HWND, UINT message, WPARAM, LPARAM lParam) {
    if (message == WM_GETMINMAXINFO) {
        reinterpret_cast<MINMAXINFO*>(lParam)->ptMinTrackSize = g_programMinimum;
        return TRUE;
    }
    return FALSE;
}

struct alignas(4) DialogTemplate {
    DLGTEMPLATE header{WS_POPUP | WS_CAPTION | WS_SYSMENU, 0, 0, 0, 0, 200, 100};
    WORD menu = 0;
    WORD windowClass = 0;
    WORD title = 0;
};

HWND CreateTestDialog(HWND owner) {
    DialogTemplate dialog;
    return CreateDialogIndirectParamW(GetModuleHandleW(nullptr), &dialog.header, owner, TestDialogProc, 0);
}

void TestCreationThroughWin32u() {
    g_programMinimum = {};
    ResetSettings();
    HWND owner = CreateUnhookedWindow(WS_POPUP);
    NtUserCreateWindowEx_Original = FindNtUserCreateWindowEx();
    void** slot = ImportSlot(GetModuleHandleW(L"user32.dll"), reinterpret_cast<void*>(NtUserCreateWindowEx_Original));
    Expect(slot != nullptr, "user32 imports NtUserCreateWindowEx");
    if (!slot) {
        DestroyWindow(owner);
        return;
    }
    SwapImport(slot, reinterpret_cast<void*>(NtUserCreateWindowEx_Hook));
    HWND unownedDialog = CreateTestDialog(nullptr);
    HWND ownedDialog = CreateTestDialog(owner);
    HWND wide = CreateWindowExW(0, kTestWindowClass, L"", WS_CAPTION | WS_SYSMENU, 10, 20, 400, 300, nullptr,
                                nullptr, GetModuleHandleW(nullptr), nullptr);
    HWND ansi = CreateWindowExA(0, "FreeResizeTestWindow", "", WS_CAPTION | WS_SYSMENU, 0, 0, 400, 300, nullptr,
                                nullptr, GetModuleHandleW(nullptr), nullptr);
    HWND tool = CreateWindowExW(WS_EX_TOOLWINDOW, kTestWindowClass, L"", WS_CAPTION | WS_SYSMENU, 0, 0, 400, 300,
                                nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    SwapImport(slot, reinterpret_cast<void*>(NtUserCreateWindowEx_Original));
    RECT rect{};
    GetWindowRect(wide, &rect);
    Expect(rect.left == 10 && rect.top == 20 && rect.right == 410 && rect.bottom == 320, "position and size pass through the hook");
    Expect(IsTracked(unownedDialog) && HasThickFrame(unownedDialog) && HasFreeResizeSubclass(unownedDialog), "an unowned dialog from a template is tracked, framed and subclassed");
    Expect(!IsTracked(ownedDialog) && !HasThickFrame(ownedDialog), "an owned dialog is left alone");
    Expect(IsTracked(wide) && HasThickFrame(wide) && IsTracked(ansi) && HasThickFrame(ansi), "CreateWindowExW and CreateWindowExA windows are tracked through win32u");
    Expect(!IsTracked(tool) && !HasThickFrame(tool), "the extended style reaches the rules");
    ReleaseTrackedWindows();
    Expect(IsFullyReleased(unownedDialog) && IsFullyReleased(wide) && IsFullyReleased(ansi), "windows tracked through win32u are released");
    for (HWND window : {unownedDialog, ownedDialog, wide, ansi, tool, owner}) {
        DestroyWindow(window);
    }
}

void TestWindowRules() {
    g_trackedProperty = GlobalAddAtomW(kTrackedPropertyName);
    g_unloading = false;
    RegisterTestWindowClass();
    TestReleaseReachesEveryTrackedWindow();
    TestMinimumIsOnlyLowered();
    TestAddedFrameIsDropped();
    TestFrameOriginFollowsTheProgram();
    TestMaximizedSizeIsRestored();
    TestMaximumTrackSizeIsOnlyRaised();
    TestStyleRewrittenWhileCreating();
    TestLaterCaptionAndAdoption();
    TestBorderlessCreation();
    TestHiddenPlaceholders();
    TestTrackedWindowSet();
    TestReleaseFromAnotherThread();
    TestCreationThroughWin32u();
    GlobalDeleteAtom(g_trackedProperty);
}

int main() {
    TestCandidateRules();
    TestStyleAfterCreation();
    TestKeepThickFrame();
    TestCallsInProgress();
    TestMinimumTrackSize();
    TestFrameOrigin();
    TestMaximumTolerance();
    TestSettingsChange();
    TestSyscallStubCheck();
    TestWindowRules();
    printf(g_failures ? "%d test(s) failed\n" : "all tests passed\n", g_failures);
    return g_failures ? 1 : 0;
}
