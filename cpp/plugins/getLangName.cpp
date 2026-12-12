// getLangName compatibility: System.getCurrentUILangName().
// The original Windows plugin calls GetUserDefaultUILanguage (or the system
// one) and returns GetLocaleInfoW(..., LOCALE_SENGLISHLANGUAGENAME), the
// English name of the language ("French", "Japanese"...). Kirikiri Z
// multi-language scripts match that name against aliases such as
// "japanese" => "jp", so a locale tag ("fr-fr") would never match and the
// game would fall back to its default language. Here the platform locale
// ("fr_FR") is mapped to the same English names.
#include "ncbind.hpp"

#include <cctype>
#include <string>

#define NCB_MODULE_NAME TJS_W("getLangName.dll")

std::string TVPGetCurrentLanguage();

namespace {
    struct LangName {
        const char *code;
        const char *name;
    };

    // ISO 639-1 code -> LOCALE_SENGLISHLANGUAGENAME as Windows returns it.
    const LangName kLangNames[] = {
        { "ar", "Arabic" },     { "cs", "Czech" },     { "da", "Danish" },
        { "de", "German" },     { "el", "Greek" },     { "en", "English" },
        { "es", "Spanish" },    { "fi", "Finnish" },   { "fr", "French" },
        { "he", "Hebrew" },     { "hu", "Hungarian" }, { "id", "Indonesian" },
        { "it", "Italian" },    { "ja", "Japanese" },  { "ko", "Korean" },
        { "nb", "Norwegian" },  { "nl", "Dutch" },     { "pl", "Polish" },
        { "pt", "Portuguese" }, { "ro", "Romanian" },  { "ru", "Russian" },
        { "sv", "Swedish" },    { "th", "Thai" },      { "tr", "Turkish" },
        { "uk", "Ukrainian" },  { "vi", "Vietnamese" }, { "zh", "Chinese" },
    };

    ttstr GetCurrentUILangName() {
        std::string tag = TVPGetCurrentLanguage();
        std::string code;
        for(char c : tag) {
            if(c == '_' || c == '-')
                break;
            code += (char)std::tolower((unsigned char)c);
        }
        if(code == "in") // legacy Java code for Indonesian
            code = "id";
        for(const LangName &l : kLangNames) {
            if(code == l.code)
                return ttstr(l.name);
        }
        return ttstr(tag.c_str());
    }
} // namespace

NCB_ATTACH_FUNCTION(getCurrentUILangName, System, GetCurrentUILangName);
