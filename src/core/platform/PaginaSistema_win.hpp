#pragma once
// ============================================================================
// src/core/platform/PaginaSistema_win.hpp — La página de códigos de la máquina (solo Windows)
//
// En un header aparte y sin nada más: diag/Utf8.cpp también se compila suelto dentro de los
// plugins de GStreamer (src/gst-plugins), que no llevan Paths_win.cpp.
// ============================================================================
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace ba::platform {

/// 1252 en español. CP_ACP ya no sirve: los nuestros corren en UTF-8 (cmake/BaUtf8.cmake).
inline unsigned leerPaginaDelSistema() {
    DWORD cp = 0;
    if (GetLocaleInfoEx(LOCALE_NAME_SYSTEM_DEFAULT, LOCALE_IDEFAULTANSICODEPAGE | LOCALE_RETURN_NUMBER,
                        reinterpret_cast<wchar_t*>(&cp), sizeof cp / sizeof(wchar_t)) == 0 ||
        cp == 0)
        return CP_ACP;
    return cp;
}

} // namespace ba::platform
#endif
