// Copyright (c) 2026 Wahkah. All rights reserved. See LICENSE.txt.
#include "ue.h"
#include <dbghelp.h>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>

namespace ue {
static uintptr_t Base;
uintptr_t VtViewportObj, VtViewportClient, FnPostRender, FnTick, FnInputKey;
static uintptr_t FnProcessEvent, FnNameCtor, FnNameToString, FnFindObject, FnLoadObject, FnMalloc, FnFree, FnInitStruct, VarObjects, VarEngine;
static int SlotProcessEvent = -1;

// Engine functions for the supported build, and the names used to find them in newer ones.
static const DWORD KnownStamp = 0xbf6e9b64, KnownSize = 0x961d000;
struct Sym { const char* name; uintptr_t* out; uint32_t rva; };
static Sym Syms[] = {
    { "?ProcessEvent@UObject@@UEAAXPEAVUFunction@@PEAX@Z", &FnProcessEvent, 0x12c69e0 },
    { "??0FName@@QEAA@PEB_WW4EFindName@@@Z", &FnNameCtor, 0x10b7120 },
    { "?ToString@FName@@QEBAXAEAVFString@@@Z", &FnNameToString, 0x10d6560 },
    { "?StaticFindObject@@YAPEAVUObject@@PEAVUClass@@PEAV1@PEB_W_N@Z", &FnFindObject, 0x12f7cb0 },
    { "?StaticLoadObject@@YAPEAVUObject@@PEAVUClass@@PEAV1@PEB_W2IPEAVUPackageMap@@_NPEBVFLinkerInstancingContext@@@Z", &FnLoadObject, 0x12f8520 },
    { "?Malloc@FMemory@@SAPEAX_KI@Z", &FnMalloc, 0xf9be40 },
    { "?Free@FMemory@@SAXPEAX@Z", &FnFree, 0xf8fef0 },
    { "?InitializeValueInternal@FStructProperty@@UEBAXPEAX@Z", &FnInitStruct, 0x12acb10 },
    { "?GUObjectArray@@3VFUObjectArray@@A", &VarObjects, 0x8b18040 },
    { "?GEngine@@3PEAVUEngine@@EA", &VarEngine, 0x8c98928 },
    { "??_7UAbioticGameViewportClient@@6BUObject@@@", &VtViewportObj, 0x78af140 },
    { "??_7UAbioticGameViewportClient@@6BFCommonViewportClient@@@", &VtViewportClient, 0x78af500 },
    { "?PostRender@UGameViewportClient@@UEAAXPEAVUCanvas@@@Z", &FnPostRender, 0x1e01c20 },
    { "?Tick@UGameViewportClient@@UEAAXM@Z", &FnTick, 0x3748b10 },
    { "?InputKey@UAbioticGameViewportClient@@UEAA_NAEBUFInputKeyEventArgs@@@Z", &FnInputKey, 0x50815d0 },
};

static bool FromSymbols(const wchar_t* exe, DWORD size) {
    HMODULE m = LoadLibraryExW(L"dbghelp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!m) return false;
    auto Opt = (decltype(&SymSetOptions))GetProcAddress(m, "SymSetOptions");
    auto Ini = (decltype(&SymInitializeW))GetProcAddress(m, "SymInitializeW");
    auto Lod = (decltype(&SymLoadModuleExW))GetProcAddress(m, "SymLoadModuleExW");
    auto Fnd = (decltype(&SymFromName))GetProcAddress(m, "SymFromName");
    auto Cln = (decltype(&SymCleanup))GetProcAddress(m, "SymCleanup");
    if (!Opt || !Ini || !Lod || !Fnd || !Cln) return false;
    HANDLE h = (HANDLE)&Syms;
    std::wstring dir(exe); dir.resize(dir.find_last_of(L'\\'));
    Opt(SYMOPT_PUBLICS_ONLY);
    if (!Ini(h, dir.c_str(), FALSE)) return false;
    bool ok = Lod(h, nullptr, exe, nullptr, Base, size, nullptr, 0) != 0;
    for (auto& s : Syms) {
        if (!ok) break;
        struct { SYMBOL_INFO i; char n[512]; } si{}; si.i.SizeOfStruct = sizeof(SYMBOL_INFO); si.i.MaxNameLen = 511;
        if (!Fnd(h, s.name, &si.i)) { Log("symbol not found: %s", s.name); ok = false; break; }
        *s.out = (uintptr_t)si.i.Address;
    }
    Cln(h);
    return ok;
}

int FindSlot(uintptr_t vt, int count, uintptr_t fn) {
    for (int i = 0; i < count; i++) if (((uintptr_t*)vt)[i] == fn) return i;
    return -1;
}

bool Init() {
    Base = (uintptr_t)GetModuleHandleW(nullptr);
    auto nt = (IMAGE_NT_HEADERS*)(Base + ((IMAGE_DOS_HEADER*)Base)->e_lfanew);
    DWORD ts = nt->FileHeader.TimeDateStamp, size = nt->OptionalHeader.SizeOfImage;
    if (ts == KnownStamp && size == KnownSize) {
        for (auto& s : Syms) *s.out = Base + s.rva;
        Log("game build recognised (%08x)", ts);
    } else {
        Log("new game build (%08x, size %x): looking up engine functions", ts, size);
        wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
        if (!FromSymbols(exe, size)) { Log("could not resolve this build; the mod stays off"); return false; }
    }
    SlotProcessEvent = FindSlot(VtViewportObj, 120, FnProcessEvent);
    if (SlotProcessEvent < 0) { Log("ProcessEvent slot not found; the mod stays off"); return false; }
    return true;
}

// ---- names and strings
std::string Narrow(const wchar_t* s, int n) {
    if (!s) return "";
    if (n < 0) n = (int)wcslen(s);
    if (!n) return "";
    int k = WideCharToMultiByte(CP_UTF8, 0, s, n, nullptr, 0, nullptr, nullptr);
    std::string r(k, 0); WideCharToMultiByte(CP_UTF8, 0, s, n, &r[0], k, nullptr, nullptr); return r;
}
std::wstring Wide(const std::string& s) {
    if (s.empty()) return L"";
    int k = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring r(k, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &r[0], k); return r;
}
FName Name(const char* s) {
    static std::unordered_map<std::string, FName> cache;
    auto it = cache.find(s); if (it != cache.end()) return it->second;
    FName n; std::wstring w = Wide(s);
    ((void*(*)(FName*, const wchar_t*, int))FnNameCtor)(&n, w.c_str(), 1);
    return cache[s] = n;
}
std::string Str(FName n) {
    FString f; ((void(*)(const FName*, FString*))FnNameToString)(&n, &f);
    std::string r = f.data && f.num > 1 ? Narrow(f.data, f.num - 1) : "";
    if (f.data) ((void(*)(void*))FnFree)(f.data);
    return r;
}
void* Malloc(size_t n) { return ((void*(*)(size_t, uint32_t))FnMalloc)(n, 0); }

// ---- objects
struct Item { UObject* o; int32_t flags, cluster, serial, refs; };
struct Objects { uint8_t head[0x10]; Item** chunks; Item* pre; int32_t maxE, numE, maxC, numC; };
static Item* ItemAt(int i) {
    auto g = (Objects*)VarObjects;
    if (i < 0 || i >= g->numE) return nullptr;
    Item* c = g->chunks[i >> 16]; return c ? c + (i & 0xffff) : nullptr;
}
static const int32_t Dead = (1 << 21) | (1 << 28);      // Garbage | Unreachable
bool Valid(const UObject* o) {
    if (!o || ((uintptr_t)o & 7) || (uintptr_t)o < 0x10000) return false;
    Item* it = nullptr;
    __try { it = ItemAt(o->index); return it && it->o == o && !(it->flags & Dead) && o->cls; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool IsA(const UObject* o, const char* cls) {
    if (!o) return false;
    FName n = Name(cls);
    for (UStruct* s = o->cls; s; s = s->super) if (s->name == n) return true;
    return false;
}
std::string ClassName(const UObject* o) { return o && o->cls ? Str(o->cls->name) : "none"; }
std::vector<UObject*> AllOf(const char* cls, int limit) {
    std::vector<UObject*> r; FName n = Name(cls);
    std::unordered_map<UStruct*, bool> seen;
    int total = ((Objects*)VarObjects)->numE;
    for (int i = 0; i < total; i++) {
        Item* it = ItemAt(i);
        if (!it || !it->o || (it->flags & Dead)) continue;
        UObject* o = it->o;
        if (!o->cls || (o->flags & 0x30)) continue;      // class defaults and archetypes
        auto f = seen.find(o->cls); bool m;
        if (f != seen.end()) m = f->second;
        else { m = false; for (UStruct* s = o->cls; s; s = s->super) if (s->name == n) { m = true; break; } seen[o->cls] = m; }
        if (m) { r.push_back(o); if (limit && (int)r.size() >= limit) break; }
    }
    return r;
}
UObject* FirstOf(const char* cls) { auto v = AllOf(cls, 1); return v.empty() ? nullptr : v[0]; }
UObject* Find(const char* path) {
    std::wstring w = Wide(path);
    UObject* o = ((UObject*(*)(void*, void*, const wchar_t*, bool))FnFindObject)(nullptr, nullptr, w.c_str(), false);
    return Valid(o) ? o : nullptr;
}
UObject* Load(const char* path) {
    if (UObject* o = Find(path)) return o;
    static UObject* objCls = nullptr; if (!objCls) objCls = Find("/Script/CoreUObject.Object");
    std::wstring w = Wide(path);
    UObject* o = ((UObject*(*)(void*, void*, const wchar_t*, const wchar_t*, uint32_t, void*, bool, void*))FnLoadObject)
        (objCls, nullptr, w.c_str(), nullptr, 0, nullptr, true, nullptr);
    if (!Valid(o)) { Log("could not load %s", path); return nullptr; }
    return o;
}
UObject* Engine() { UObject* e = *(UObject**)VarEngine; return Valid(e) ? e : nullptr; }

// ---- properties
static void Miss(const char* what, UStruct* st, const char* n) {
    static std::unordered_set<std::string> seen;
    std::string k = std::string(what) + " '" + n + "' is not on " + (st ? Str(st->name) : "null");
    if (seen.insert(k).second) Log("missing: %s", k.c_str());
}
enum Kind { K_None, K_Double, K_Float, K_Int, K_Byte, K_Bool, K_Int64, K_Short, K_Enum, K_Name, K_Obj, K_Struct, K_Array, K_Str, K_Text };
static Kind KindOf(const FProperty* p) {
    static std::unordered_map<uint32_t, Kind> m;
    if (m.empty()) {
        struct { const char* n; Kind k; } t[] = { {"DoubleProperty",K_Double},{"FloatProperty",K_Float},{"IntProperty",K_Int},{"UInt32Property",K_Int},{"ByteProperty",K_Byte},{"Int8Property",K_Byte},
            {"BoolProperty",K_Bool},{"Int64Property",K_Int64},{"UInt64Property",K_Int64},{"Int16Property",K_Short},{"UInt16Property",K_Short},{"EnumProperty",K_Enum},{"NameProperty",K_Name},{"ObjectProperty",K_Obj},{"ObjectPtrProperty",K_Obj},{"ClassProperty",K_Obj},{"ClassPtrProperty",K_Obj},
            {"StructProperty",K_Struct},{"ArrayProperty",K_Array},{"StrProperty",K_Str},{"TextProperty",K_Text} };
        for (auto& e : t) m[Name(e.n).idx] = e.k;
    }
    auto it = m.find(p->cls->name.idx); return it == m.end() ? K_None : it->second;
}
FProperty* Ref::prop(const char* n, bool quiet) const {
    if (!st || !base) return nullptr;
    FName k = Name(n);
    for (FProperty* p = st->propLink; p; p = p->linkNext) if (p->name == k) return p;
    // Blueprint-made structs append "_<number>_<guid>" to every field name.
    if (st->cls && st->cls->name == Name("UserDefinedStruct")) {
        size_t l = strlen(n);
        for (FProperty* p = st->propLink; p; p = p->linkNext) {
            std::string s = Str(p->name);
            if (s.size() > l + 33 && !s.compare(0, l, n) && s[l] == '_' && isdigit((unsigned char)s[l + 1])) return p;
        }
    }
    if (!quiet) Miss("property", st, n);
    return nullptr;
}
void* Ref::ptr(const char* n, int size) const {
    FProperty* p = prop(n); if (!p) return nullptr;
    if (size && p->elemSize != size) { Miss("property of that size", st, n); return nullptr; }
    return base + p->offset;
}
double Ref::num(const char* n) const {
    FProperty* p = prop(n); if (!p) return 0;
    uint8_t* a = base + p->offset;
    switch (KindOf(p)) {
    case K_Double: return *(double*)a; case K_Float: return *(float*)a; case K_Int: return *(int32_t*)a; case K_Byte: return *a;
    case K_Enum: return p->elemSize == 1 ? *a : *(int32_t*)a; case K_Int64: return (double)*(int64_t*)a; case K_Short: return *(int16_t*)a;
    case K_Bool: return (a[p->byteOffset] & p->fieldMask) ? 1 : 0; default: Miss("number", st, n); return 0;
    }
}
bool Ref::set(const char* n, double v) const {
    FProperty* p = prop(n); if (!p) return false;
    uint8_t* a = base + p->offset;
    switch (KindOf(p)) {
    case K_Double: *(double*)a = v; break; case K_Float: *(float*)a = (float)v; break; case K_Int: *(int32_t*)a = (int32_t)v; break;
    case K_Byte: *a = (uint8_t)v; break; case K_Enum: if (p->elemSize == 1) *a = (uint8_t)v; else *(int32_t*)a = (int32_t)v; break;
    case K_Int64: *(int64_t*)a = (int64_t)v; break; case K_Short: *(int16_t*)a = (int16_t)v; break;
    case K_Bool: a[p->byteOffset] = (uint8_t)((a[p->byteOffset] & ~p->fieldMask) | (v != 0 ? p->byteMask : 0)); break;
    default: Miss("number", st, n); return false;
    }
    return true;
}
UObject* Ref::obj(const char* n) const {
    FProperty* p = prop(n); if (!p || KindOf(p) != K_Obj) return nullptr;
    UObject* o = *(UObject**)(base + p->offset); return Valid(o) ? o : nullptr;
}
bool Ref::setObj(const char* n, UObject* o) const {
    FProperty* p = prop(n); if (!p || KindOf(p) != K_Obj) { if (p) Miss("object", st, n); return false; }
    *(UObject**)(base + p->offset) = o; return true;
}
FName Ref::name(const char* n) const { void* p = ptr(n, 8); return p ? *(FName*)p : FName{}; }
bool Ref::setName(const char* n, FName v) const { void* p = ptr(n, 8); if (!p) return false; *(FName*)p = v; return true; }
Ref Ref::sub(const char* n) const {
    FProperty* p = prop(n); if (!p || KindOf(p) != K_Struct) return Ref();
    return Ref(p->strct, base + p->offset);
}
std::string Ref::str(const char* n) const {
    FString* f = (FString*)ptr(n, 16); return f && f->data && f->num > 1 ? Narrow(f->data, f->num - 1) : "";
}
Arr::Arr(const Ref& r, const char* n) {
    FProperty* p = r.prop(n); if (!p || KindOf(p) != K_Array) return;
    a = (RawArray*)(r.base + p->offset); inner = p->inner;
}

// ---- calls
UFunction* FindFn(UObject* o, const char* name) {
    if (!Valid(o)) return nullptr;
    FName n = Name(name);
    for (UStruct* c = o->cls; c; c = c->super)
        for (UField* f = c->children; f; f = f->next)
            if (f->name == n && f->cls && IsA(f, "Function")) return (UFunction*)f;
    Miss("function", o->cls, name);
    return nullptr;
}
Call::Call(UObject* obj, const char* fn) : o(obj), f(FindFn(obj, fn)) {
    if (!f) return;
    buf.assign((std::max)((int)f->parmsSize, f->size) + 64, 0);
    p = Ref(f, buf.data());
    // Struct arguments that need construction (the game's row references hold a hidden
    // function-table pointer) are built by the engine; zeroes are enough for the rest.
    for (FProperty* q = f->propLink; q; q = q->linkNext)
        if ((q->propFlags & 0x80) && !(q->propFlags & 0x200) && KindOf(q) == K_Struct) ((void(*)(FProperty*, void*))FnInitStruct)(q, buf.data() + q->offset);
}
Call::~Call() { for (auto s : strs) delete s; }
Call& Call::s(const char* k, const std::string& v) {
    if (!f) return *this;
    if (FString* d = (FString*)p.ptr(k, 16)) {
        auto w = new std::wstring(Wide(v)); strs.push_back(w);
        d->data = &(*w)[0]; d->num = d->max = v.empty() ? 0 : (int)w->size() + 1;
    }
    return *this;
}
const char* Call::arg(int i) {
    static std::string s[8]; static int k;
    if (f) for (FProperty* q = f->propLink; q; q = q->linkNext)
        if ((q->propFlags & 0x80) && !i--) { k = (k + 1) & 7; s[k] = Str(q->name); return s[k].c_str(); }
    return "";
}
bool Call::run() {
    if (!f || !Valid(o)) return false;
    ((void(*)(UObject*, UFunction*, void*))o->vt[SlotProcessEvent])(o, f, buf.data());
    return true;
}

// ---- data tables
std::vector<Row> Rows(UObject* t) {
    std::vector<Row> r; if (!Valid(t) || !IsA(t, "DataTable")) return r;
    struct El { FName k; uint8_t* v; int32_t next, hash; };
    uint8_t* m = (uint8_t*)t + 0x30;
    RawArray* a = (RawArray*)m; uint32_t* inl = (uint32_t*)(m + 0x10); uint32_t* sec = *(uint32_t**)(m + 0x20); int bits = *(int32_t*)(m + 0x28);
    uint32_t* w = sec ? sec : inl;
    for (int i = 0; i < a->num && i < bits; i++)
        if (w[i >> 5] & (1u << (i & 31))) { El* e = (El*)a->data + i; r.push_back({ e->k, e->v }); }
    return r;
}
UStruct* RowStruct(UObject* t) { return Valid(t) ? *(UStruct**)((uint8_t*)t + 0x28) : nullptr; }
std::string TextToString(Ref r, const char* prop) {
    FProperty* p = r.prop(prop, true); if (!p || KindOf(p) != K_Text) return "";
    UObject* lib = Find("/Script/Engine.Default__KismetTextLibrary"); if (!lib) return "";
    Call c(lib, "Conv_TextToString"); if (!c.f) return "";
    void* d = c.p.ptr("InText", p->elemSize); if (!d) return "";
    memcpy(d, r.base + p->offset, p->elemSize);
    c.run(); return c.p.str("ReturnValue");
}
}
