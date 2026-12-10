// getLangName compatibility: System.getCurrentUILangName().
// The original Windows plugin returns the user interface language; here it
// comes from the platform locale, as a BCP 47 style tag ("en-us").
#include "ncbind.hpp"

#include <algorithm>
#include <string>

#define NCB_MODULE_NAME TJS_W("getLangName.dll")

std::string TVPGetCurrentLanguage();

namespace {
    ttstr GetCurrentUILangName() {
        std::string tag = TVPGetCurrentLanguage();
        std::replace(tag.begin(), tag.end(), '_', '-');
        return ttstr(tag.c_str());
    }
} // namespace

NCB_ATTACH_FUNCTION(getCurrentUILangName, System, GetCurrentUILangName);
