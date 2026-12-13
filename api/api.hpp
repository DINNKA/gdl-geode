#pragma once
#include "stringPatch.hpp"
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <Geode/Geode.hpp>

using namespace geode::prelude;

namespace gdl {
    enum Language {
        GDL_ENGLISH,
        GDL_RUSSIAN
    };

    GDLAPI_DLL Language getCurrentLanguage();

    GDLAPI_DLL const char* getLanguageName(Language language = getCurrentLanguage());
    GDLAPI_DLL const char* getLanguageCodename(Language language = getCurrentLanguage());

    GDLAPI_DLL const char* getTranslation(const char* id, Language language = getCurrentLanguage());
    GDLAPI_DLL std::optional<std::string> tryTranslate(std::string_view text, Language language = getCurrentLanguage());
    GDLAPI_DLL size_t getTranslationCount(Language language = getCurrentLanguage());
    GDLAPI_DLL void addTranslation(const char* id, Language language, const char* translatedStr);
    GDLAPI_DLL void addTranslations(const char* id, std::initializer_list<std::pair<Language, const char*>> translations);
    GDLAPI_DLL void addTranslationsFromFile(Language language, std::filesystem::path pathToJson);
};

GDLAPI_DLL const char* operator""_gdl(const char* str, size_t size);