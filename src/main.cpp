// Copyright (c) 2026 Wahkah. All rights reserved. See LICENSE.txt.
//
// Loader: this DLL is named dsound.dll and sits next to the game's exe, so Windows
// loads it with the game. Sound calls are passed on to the real dsound.dll.
// Then three entries of the game viewport's function table are pointed here:
// Tick (menu + cheats), PostRender (drawing) and InputKey (hiding menu keys from the game).
#include "ue.h"
#include "pages.h"
#include "features.h"
#include <cstdarg>
#include <cstdio>

std::wstring g_dir;
static CRITICAL_SECTION logLock;
void Log(const char* fmt, ...) {
    char b[1024]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    SYSTEMTIME t; GetLocalTime(&t);
    EnterCriticalSection(&logLock);
    FILE* f = nullptr;
    if (!_wfopen_s(&f, (g_dir + L"\\log.txt").c_str(), L"a") && f) { fprintf(f, "%02d:%02d:%02d %s\n", t.wHour, t.wMinute, t.wSecond, b); fclose(f); }
    LeaveCriticalSection(&logLock);
}

// ---------------------------------------------------------------- hooks
static void(*oTick)(ue::UObject*, float);
static void(*oPostRender)(ue::UObject*, ue::UObject*);
static bool(*oInputKey)(void*, const void*);
static int faults; static bool off;

static int Fault(const char* where, EXCEPTION_POINTERS* e) {
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_STACK_OVERFLOW) return EXCEPTION_CONTINUE_SEARCH;
    uintptr_t at = (uintptr_t)e->ExceptionRecord->ExceptionAddress, game = (uintptr_t)GetModuleHandleW(nullptr); HMODULE me = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&Fault, &me);
    Log("FAULT in %s: %08x at %p (game+%llx, mod+%llx), menu: %s", where, e->ExceptionRecord->ExceptionCode, (void*)at, (unsigned long long)(at - game), (unsigned long long)(at - (uintptr_t)me), ui::where().c_str());
    if (faults < 3) {                       // who called it
        CONTEXT c = *e->ContextRecord; std::string t;
        for (int i = 0; i < 16 && c.Rip; i++) {
            DWORD64 base; auto f = RtlLookupFunctionEntry(c.Rip, &base, nullptr); char b[32];
            snprintf(b, sizeof b, "%s+%llx ", base == game ? "game" : base == (uintptr_t)me ? "mod" : "other", (unsigned long long)(c.Rip - base)); t += b;
            if (!f) { c.Rip = *(DWORD64*)c.Rsp; c.Rsp += 8; continue; }
            void* h; DWORD64 fr; RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, f, &c, &h, &fr, nullptr);
        }
        Log("  from: %s", t.c_str());
    }
    if (++faults >= 25) { off = true; Log("too many faults; the mod is off until the game restarts"); }
    return EXCEPTION_EXECUTE_HANDLER;
}
static void TickBody(ue::UObject* vp, float dt) {
    static bool first = true;
    if (first) { first = false; Log("running on the game thread"); feat::LoadSettings(); ui::start(homePage); }
    feat::viewport = vp;
#ifdef MENYOO_TEST
    void TestTick(); TestTick();
#endif
    ui::tick(); feat::Tick(dt); feat::AutoSave();
}
static void hkTick(ue::UObject* vp, float dt) {
    oTick(vp, dt);
    if (off) return;
    __try { TickBody(vp, dt); } __except (Fault("tick", GetExceptionInformation())) { feat::Abort(); }
}
static void hkPostRender(ue::UObject* vp, ue::UObject* canvas) {
    oPostRender(vp, canvas);
    if (off) return;
    __try { ui::paint(canvas); } __except (Fault("draw", GetExceptionInformation())) {}
}
static bool Swallow(const void* args) {
    using ue::Name;
    ue::FName k = *(const ue::FName*)((const uint8_t*)args + 0x10);         // FInputKeyEventArgs::Key.KeyName
    static const ue::FName open = Name("Multiply"), nav[] = { Name("NumPadZero"), Name("NumPadTwo"), Name("NumPadFour"), Name("NumPadFive"), Name("NumPadSix"), Name("NumPadEight") };
    static const ue::FName mouse[] = { Name("LeftMouseButton"), Name("RightMouseButton"), Name("MiddleMouseButton") };
    if (k == open) return true;
    if (!ui::visible()) return false;
    if (ui::entry.active) {                                                     // letters go to the search box, not the game
        if (*(const int*)((const uint8_t*)args + 0x28) == 1) return false;  // releases still reach the game
        for (auto& m : mouse) if (k == m) return false;
        return true;
    }
    for (auto& n : nav) if (k == n) return true;
    return false;
}
static bool hkInputKey(void* self, const void* args) {
    if (!off) { __try { if (Swallow(args)) return true; } __except (Fault("input", GetExceptionInformation())) {} }
    return oInputKey(self, args);
}

static bool Patch(uintptr_t vt, int count, uintptr_t fn, void* hook, void** orig, const char* what) {
    void** v = (void**)vt;
    for (int i = 0; i < count; i++) {
        if ((uintptr_t)v[i] != fn) continue;
        *orig = v[i]; DWORD old;
        if (!VirtualProtect(v + i, 8, PAGE_READWRITE, &old)) return false;
        InterlockedExchangePointer(v + i, hook); VirtualProtect(v + i, 8, old, &old);
        Log("hooked %s (slot %d)", what, i); return true;
    }
    Log("%s not found in the function table", what); return false;
}
static DWORD WINAPI Start(void*) {
    if (!ue::Init()) return 0;
    if (Patch(ue::VtViewportObj, 120, ue::FnPostRender, (void*)hkPostRender, (void**)&oPostRender, "PostRender")
        && Patch(ue::VtViewportClient, 59, ue::FnInputKey, (void*)hkInputKey, (void**)&oInputKey, "InputKey")
        && Patch(ue::VtViewportObj, 120, ue::FnTick, (void*)hkTick, (void**)&oTick, "Tick"))
        Log("ready: press Numpad * in game");
    return 0;
}

// ---------------------------------------------------------------- skipping the intro logos
// The engine plays Content\\Movies\\ABF_SplashScreens.bk2 at startup and goes straight on
// when a startup movie is missing, so with the setting on the game is told it is missing.
static bool IsIntro(const wchar_t* p) { size_t n = p ? wcslen(p) : 0; static const wchar_t f[] = L"ABF_SplashScreens.bk2"; const size_t m = 21; return n >= m && !_wcsicmp(p + n - m, f); }
static decltype(&CreateFileW) oCreateFileW; static decltype(&CreateFileA) oCreateFileA; static decltype(&GetFileAttributesW) oAttrW; static decltype(&GetFileAttributesExW) oAttrExW;
static void SkippedOnce() { static bool said = false; if (!said) { said = true; Log("intro logos skipped"); } SetLastError(ERROR_FILE_NOT_FOUND); }
static HANDLE WINAPI hkCreateFileW(LPCWSTR p, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES q, DWORD c, DWORD f, HANDLE t) { if (IsIntro(p)) { SkippedOnce(); return INVALID_HANDLE_VALUE; } return oCreateFileW(p, a, s, q, c, f, t); }
static HANDLE WINAPI hkCreateFileA(LPCSTR p, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES q, DWORD c, DWORD f, HANDLE t) { if (p && strstr(p, "ABF_SplashScreens.bk2")) { SkippedOnce(); return INVALID_HANDLE_VALUE; } return oCreateFileA(p, a, s, q, c, f, t); }
static DWORD WINAPI hkAttrW(LPCWSTR p) { if (IsIntro(p)) { SkippedOnce(); return INVALID_FILE_ATTRIBUTES; } return oAttrW(p); }
static BOOL WINAPI hkAttrExW(LPCWSTR p, GET_FILEEX_INFO_LEVELS l, LPVOID d) { if (IsIntro(p)) { SkippedOnce(); return FALSE; } return oAttrExW(p, l, d); }
static void Import(const char* name, void* hook, void** orig) {        // repoint one Windows call in the game's import table
    uintptr_t b = (uintptr_t)GetModuleHandleW(nullptr); auto nt = (IMAGE_NT_HEADERS*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew);
    for (auto d = (IMAGE_IMPORT_DESCRIPTOR*)(b + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress); d->Name; d++) {
        if (!d->OriginalFirstThunk) continue;
        auto n = (IMAGE_THUNK_DATA*)(b + d->OriginalFirstThunk), f = (IMAGE_THUNK_DATA*)(b + d->FirstThunk);
        for (; n->u1.AddressOfData; n++, f++) {
            if (IMAGE_SNAP_BY_ORDINAL(n->u1.Ordinal) || strcmp(((IMAGE_IMPORT_BY_NAME*)(b + n->u1.AddressOfData))->Name, name)) continue;
            *orig = (void*)f->u1.Function; DWORD old;
            if (VirtualProtect(&f->u1.Function, 8, PAGE_READWRITE, &old)) { f->u1.Function = (ULONGLONG)hook; VirtualProtect(&f->u1.Function, 8, old, &old); }
            return;
        }
    }
}
static void SkipIntro() {
    bool on = true; FILE* f = nullptr; char l[256];                     // settings.ini, read early; on unless it says otherwise
    if (!_wfopen_s(&f, (g_dir + L"\\settings.ini").c_str(), L"r") && f) { while (fgets(l, sizeof l, f)) if (!strncmp(l, "skipIntro=", 10)) on = l[10] != '0'; fclose(f); }
    if (!on) return;
    Import("CreateFileW", (void*)hkCreateFileW, (void**)&oCreateFileW); Import("CreateFileA", (void*)hkCreateFileA, (void**)&oCreateFileA);
    Import("GetFileAttributesW", (void*)hkAttrW, (void**)&oAttrW); Import("GetFileAttributesExW", (void*)hkAttrExW, (void**)&oAttrExW);
}

// ---------------------------------------------------------------- passing dsound on
static FARPROC Real(const char* name) {
    static HMODULE m = [] { wchar_t p[MAX_PATH]; GetSystemDirectoryW(p, MAX_PATH); return LoadLibraryW((std::wstring(p) + L"\\dsound.dll").c_str()); }();
    return m ? GetProcAddress(m, name) : nullptr;
}
#define FWD(name, args, call) extern "C" HRESULT WINAPI my_##name args { static auto f = (HRESULT(WINAPI*) args)Real(#name); return f ? f call : E_FAIL; }
FWD(DirectSoundCreate, (void* a, void* b, void* c), (a, b, c))
FWD(DirectSoundEnumerateA, (void* a, void* b), (a, b))
FWD(DirectSoundEnumerateW, (void* a, void* b), (a, b))
FWD(DllCanUnloadNow, (), ())
FWD(DllGetClassObject, (void* a, void* b, void* c), (a, b, c))
FWD(DirectSoundCaptureCreate, (void* a, void* b, void* c), (a, b, c))
FWD(DirectSoundCaptureEnumerateA, (void* a, void* b), (a, b))
FWD(DirectSoundCaptureEnumerateW, (void* a, void* b), (a, b))
FWD(GetDeviceID, (void* a, void* b), (a, b))
FWD(DirectSoundFullDuplexCreate, (void* a, void* b, void* c, void* d, void* e, DWORD f1, void* g, void* h, void* i, void* j), (a, b, c, d, e, f1, g, h, i, j))
FWD(DirectSoundCreate8, (void* a, void* b, void* c), (a, b, c))
FWD(DirectSoundCaptureCreate8, (void* a, void* b, void* c), (a, b, c))

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, void*) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(h);
    wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH);
    if (!wcsstr(p, L"AbioticFactor-Win64-Shipping")) return TRUE;           // only ever act inside the game
    GetModuleFileNameW(h, p, MAX_PATH); g_dir = p; g_dir.resize(g_dir.find_last_of(L'\\')); g_dir += L"\\AbioticMenyoo";
    CreateDirectoryW(g_dir.c_str(), nullptr); DeleteFileW((g_dir + L"\\log.txt").c_str());
    InitializeCriticalSection(&logLock);
    Log("Abiotic Menyoo " VERSION);
    SkipIntro();
    if (HANDLE t = CreateThread(nullptr, 0, Start, nullptr, 0, nullptr)) CloseHandle(t);
    return TRUE;
}
