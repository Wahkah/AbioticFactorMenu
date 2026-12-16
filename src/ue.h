// Copyright (c) 2026 Wahkah. All rights reserved. See LICENSE.txt.
//
// Access to the game's Unreal Engine runtime.
#pragma once
#include <windows.h>
#include <cstdint>
#include <string>
#include <vector>

void Log(const char* fmt, ...);
extern std::wstring g_dir;              // folder the mod keeps its files in

namespace ue {

struct FName { uint32_t idx = 0, num = 0; bool operator==(const FName& o) const { return idx == o.idx && num == o.num; } bool none() const { return idx == 0; } };
struct FString { wchar_t* data = nullptr; int32_t num = 0, max = 0; };
struct RawArray { uint8_t* data; int32_t num, max; };
struct Vec { double x = 0, y = 0, z = 0; };
struct Vec2 { double x = 0, y = 0; };
struct Rot { double pitch = 0, yaw = 0, roll = 0; };
struct Color { float r = 1, g = 1, b = 1, a = 1; };

struct UStruct;
struct UObject {
    void** vt; int32_t flags; int32_t index; UStruct* cls; FName name; UObject* outer;
};
struct FFieldClass { FName name; };
struct FField { void* vt; FFieldClass* cls; void* owner; FField* next; FName name; uint32_t flags; uint32_t pad; };
struct FProperty : FField {
    int32_t arrayDim, elemSize; uint64_t propFlags; uint16_t repIndex; uint8_t repCond; uint8_t pad2;
    int32_t offset; FProperty* linkNext; FProperty *a, *b, *c; FName repNotify;
    union { struct { uint8_t fieldSize, byteOffset, byteMask, fieldMask; }; UStruct* strct; void* ext0; };
    FProperty* inner;                   // FArrayProperty only
};
struct UField : UObject { UField* next; };
struct UStruct : UField {
    uint8_t baseChain[0x10]; UStruct* super; UField* children; FField* childProps;
    int32_t size, minAlign; RawArray script; FProperty* propLink; uint8_t rest[0x38];
};
struct UFunction : UStruct { uint32_t fnFlags; uint8_t numParms, pad; uint16_t parmsSize, retOffset; };
static_assert(offsetof(UStruct, super) == 0x40 && offsetof(UStruct, script) == 0x60 && offsetof(UStruct, propLink) == 0x70, "UStruct");
static_assert(offsetof(UFunction, fnFlags) == 0xb0 && offsetof(UFunction, parmsSize) == 0xb6, "UFunction");
static_assert(offsetof(FProperty, offset) == 0x44 && offsetof(FProperty, strct) == 0x70 && offsetof(FProperty, inner) == 0x78, "FProperty");

bool Init();                            // resolve engine addresses; false = do not touch the game
extern uintptr_t VtViewportObj, VtViewportClient, FnPostRender, FnTick, FnInputKey;

FName Name(const char* s);              // cached, adds the name if it is new
std::string Str(FName n);
std::wstring Wide(const std::string& s);
std::string Narrow(const wchar_t* s, int n = -1);

bool Valid(const UObject* o);           // still alive in the object table
bool IsA(const UObject* o, const char* cls);
std::string ClassName(const UObject* o);
UObject* Find(const char* path);        // already loaded object
UObject* Load(const char* path);        // load it if needed
std::vector<UObject*> AllOf(const char* cls, int limit = 0);
UObject* FirstOf(const char* cls);
UObject* Engine();
void* Malloc(size_t n);

// A view on an object or struct value. Every access is checked; a missing
// property is logged once and reads as zero.
struct Ref {
    UStruct* st = nullptr; uint8_t* base = nullptr;
    Ref() {}
    Ref(UObject* o) : st(o ? o->cls : nullptr), base((uint8_t*)o) {}
    Ref(UStruct* s, void* b) : st(s), base((uint8_t*)b) {}
    explicit operator bool() const { return st && base; }
    FProperty* prop(const char* n, bool quiet = false) const;
    bool has(const char* n) const { return prop(n, true) != nullptr; }
    void* ptr(const char* n, int size = 0) const;
    double num(const char* n) const;
    bool set(const char* n, double v) const;        // numbers, enums and bools
    bool on(const char* n) const { return num(n) != 0; }
    UObject* obj(const char* n) const;              // null when dead
    bool setObj(const char* n, UObject* o) const;
    FName name(const char* n) const;
    bool setName(const char* n, FName v) const;
    Ref sub(const char* n) const;                   // struct property
    std::string str(const char* n) const;           // FString
    template <class T> bool raw(const char* n, const T& v) const { void* p = ptr(n, sizeof(T)); if (!p) return false; memcpy(p, &v, sizeof(T)); return true; }
    template <class T> T get(const char* n) const { T v{}; if (void* p = ptr(n, sizeof(T))) memcpy(&v, p, sizeof(T)); return v; }
};
struct Arr {
    RawArray* a = nullptr; FProperty* inner = nullptr;
    Arr(const Ref& r, const char* n);
    int size() const { return a && a->data && inner && a->num > 0 && a->num < 100000 ? a->num : 0; }
    uint8_t* at(int i) const { return a->data + (size_t)i * inner->elemSize; }
    UObject* obj(int i) const { UObject* o = *(UObject**)at(i); return Valid(o) ? o : nullptr; }
    Ref ref(int i) const { return Ref(inner->strct, at(i)); }
};

UFunction* FindFn(UObject* o, const char* name);
// Call a game function with arguments given by name.
struct Call {
    UObject* o; UFunction* f; std::vector<uint8_t> buf; std::vector<std::wstring*> strs; Ref p;
    Call(UObject* obj, const char* fn);
    ~Call();
    Call(const Call&) = delete;
    Call& n(const char* k, double v) { if (f) p.set(k, v); return *this; }
    Call& ob(const char* k, UObject* v) { if (f) p.setObj(k, v); return *this; }
    Call& nm(const char* k, FName v) { if (f) p.setName(k, v); return *this; }
    Call& s(const char* k, const std::string& v);
    template <class T> Call& r(const char* k, const T& v) { if (f) p.raw(k, v); return *this; }
    const char* arg(int i);             // name of the i-th argument, for functions whose names are not known
    bool run();
};

// Data table rows: row name + pointer to the row struct
struct Row { FName name; uint8_t* data; };
std::vector<Row> Rows(UObject* table);
UStruct* RowStruct(UObject* table);
std::string TextToString(Ref r, const char* prop);
}
