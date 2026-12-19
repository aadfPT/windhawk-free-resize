#define WH_MOD_ID L"free-resize"
#define WH_MOD_VERSION L"test"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

std::vector<std::wstring> g_excludedEntries;

extern "C" {
int InternalWh_GetIntSetting(void*, PCWSTR, va_list) { return 0; }
PCWSTR InternalWh_GetStringSetting(void*, PCWSTR, va_list args) {
    int index = va_arg(args, int);
    std::wstring value = index < static_cast<int>(g_excludedEntries.size()) ? g_excludedEntries[index] : L"";
    auto* copy = static_cast<wchar_t*>(malloc((value.size() + 1) * sizeof(wchar_t)));
    wcscpy(copy, value.c_str());
    return copy;
}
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

void TestCandidateRules() {
    g_settings = Settings{};
    Expect(IsResizableCandidate(WS_OVERLAPPEDWINDOW, 0, nullptr, 800, 600), "captioned top-level window is a candidate");
    Expect(!IsResizableCandidate(WS_CAPTION | WS_CHILD, 0, nullptr, 800, 600), "child window is not a candidate");
    Expect(!IsResizableCandidate(WS_OVERLAPPEDWINDOW, 0, reinterpret_cast<HWND>(1), 800, 600), "owned window is not a candidate");
    Expect(!IsResizableCandidate(WS_OVERLAPPEDWINDOW, WS_EX_TOOLWINDOW, nullptr, 800, 600), "tool window is not a candidate");
    Expect(!IsResizableCandidate(WS_POPUP, 0, nullptr, 800, 600), "borderless popup is skipped by default");
    g_settings.includeBorderless = true;
    Expect(IsResizableCandidate(WS_POPUP, 0, nullptr, 800, 600), "large borderless popup is a candidate when enabled");
    Expect(!IsResizableCandidate(WS_POPUP, 0, nullptr, 100, 80), "small borderless popup is skipped");
}

void TestMinimumTrackSize() {
    g_settings = Settings{};
    POINT atDefaultDpi = MinimumTrackSize(96);
    Expect(atDefaultDpi.x >= 240 && atDefaultDpi.y >= 160, "minimum honours the configured floor at 96 dpi");
    POINT atDoubleDpi = MinimumTrackSize(192);
    Expect(atDoubleDpi.x >= 480 && atDoubleDpi.y >= 320, "minimum scales with dpi");
    g_settings.minimumWidth = 0;
    g_settings.minimumHeight = 0;
    POINT systemOnly = MinimumTrackSize(96);
    Expect(systemOnly.x >= GetSystemMetricsForDpi(SM_CXMINTRACK, 96), "system minimum applies when the floor is zero");
}

void TestFrameOrigin() {
    Expect(FrameOriginForStyle(WS_CAPTION) == FrameOrigin::AddedByMod, "missing frame is recorded as added");
    Expect(FrameOriginForStyle(WS_OVERLAPPEDWINDOW) == FrameOrigin::AlreadyPresent, "existing frame is recorded as present");
}

void TestExclusionList() {
    g_excludedEntries = {L"game.exe", L"", L"Other.exe"};
    Expect(IsProcessNameExcluded(L"GAME.EXE"), "match ignores case");
    Expect(IsProcessNameExcluded(L"other.exe"), "entry after a blank one is still read");
    Expect(!IsProcessNameExcluded(L"stremio.exe"), "unlisted program is not excluded");
    g_excludedEntries.clear();
    Expect(!IsProcessNameExcluded(L"game.exe"), "empty list excludes nothing");
}

void TestFileNameFromPath() {
    Expect(wcscmp(FileNameFromPath(L"C:\\Program Files\\App\\app.exe"), L"app.exe") == 0, "file name is taken after the last separator");
    Expect(wcscmp(FileNameFromPath(L"app.exe"), L"app.exe") == 0, "bare file name is returned unchanged");
}

int main() {
    TestCandidateRules();
    TestMinimumTrackSize();
    TestFrameOrigin();
    TestExclusionList();
    TestFileNameFromPath();
    printf(g_failures ? "%d test(s) failed\n" : "all tests passed\n", g_failures);
    return g_failures ? 1 : 0;
}
