#pragma once
// Langue de l'interface : francais si Windows est en francais, anglais sinon.
// Interface language: French when Windows is set to French, English otherwise.
#include <string>
#ifdef _WIN32
#include <windows.h>
#endif

namespace lang
{
inline bool french()
{
#ifdef _WIN32
    static const bool fr = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_FRENCH;
    return fr;
#else
    return false;
#endif
}

inline const char *tr(const char *fr, const char *en)
{
    return french() ? fr : en;
}
} // namespace lang
