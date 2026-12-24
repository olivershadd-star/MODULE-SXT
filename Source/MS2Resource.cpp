// MODULE-SXT (ANKS Labs) : lit l'archive des presets Surge rangée dans les ressources du programme. GPL-3.0-or-later.
#include <cstddef>
#ifdef _WIN32
 #define WIN32_LEAN_AND_MEAN
 #define NOMINMAX
 #include <windows.h>

bool ms2EmbeddedPresets (const void*& data, size_t& size)
{
    HMODULE mod = nullptr;
    if (! GetModuleHandleExW (GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                              reinterpret_cast<LPCWSTR> (&ms2EmbeddedPresets), &mod))
        return false;
    HRSRC res = FindResourceW (mod, L"MS2_SURGE_PRESETS", MAKEINTRESOURCEW (10)); // RT_RCDATA
    if (res == nullptr) return false;
    HGLOBAL h = LoadResource (mod, res);
    if (h == nullptr) return false;
    data = LockResource (h);
    size = (size_t) SizeofResource (mod, res);
    return data != nullptr && size > 0;
}
#else
bool ms2EmbeddedPresets (const void*&, size_t&) { return false; }
#endif
