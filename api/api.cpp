#include <Geode/Geode.hpp>
#include <asp/fs/std.hpp>
#include <shared_mutex>
#include <unordered_map>
#include "api.hpp"
#include "utils.hpp"

using namespace geode::prelude;

namespace gdl {
    namespace {
        struct TransparentStringHash {
            using is_transparent = void;
            size_t operator()(std::string_view sv) const noexcept {
                return std::hash<std::string_view>{}(sv);
            }
        };

        using TranslationMap = std::unordered_map<std::string, std::string, TransparentStringHash, std::equal_to<>>;

        static std::unordered_map<Language, TranslationMap> apiStrings;
        static std::shared_mutex apiMutex;

        std::string normalizeLineEndings(std::string_view text) {
            std::string out;
            out.reserve(text.size());
            for (size_t i = 0; i < text.size(); ++i) {
                if (text[i] == '\r' && i + 1 < text.size() && text[i + 1] == '\n') {
                    continue;
                }
                out.push_back(text[i]);
            }
            return out;
        }
    }

    Language getCurrentLanguage() {
        auto* mod = Mod::get();
        if (mod && mod->hasSetting("language")) {
            return mod->getSettingValue<std::string>("language") == "English"
                ? Language::GDL_ENGLISH
                : Language::GDL_RUSSIAN;
        }
        return (Language)mod->getSavedValue<int>("language-id", Language::GDL_RUSSIAN);
    }

    const char* getLanguageName(Language language) {
        switch(language) {
            case GDL_ENGLISH: return "English";
            case GDL_RUSSIAN: return "Русский";
            default:          return "Unknown";
        }
    }

    const char* getLanguageCodename(Language language) {
        switch(language) {
            case GDL_ENGLISH: return "en";
            case GDL_RUSSIAN: return "ru";
            default:          return "en";
        }
    }

    void addTranslation(const char* id, Language language, const char* translatedStr) {
        if (!id || !*id || !translatedStr || !*translatedStr) {
            return;
        }

        std::unique_lock lock(apiMutex);
        auto key = normalizeLineEndings(id);
        apiStrings[language][std::move(key)] = translatedStr;
    }

    std::optional<std::string> tryTranslate(std::string_view text, Language language) {
        if (language == Language::GDL_ENGLISH || text.empty()) {
            return std::nullopt;
        }

        std::shared_lock lock(apiMutex);
        auto langIt = apiStrings.find(language);
        if (langIt == apiStrings.end()) {
            return std::nullopt;
        }

        auto const& map = langIt->second;
        if (text.find('\r') == std::string_view::npos) {
            if (auto it = map.find(text); it != map.end() && !it->second.empty() && it->second != text) {
                return it->second;
            }
            return std::nullopt;
        }

        auto normalized = normalizeLineEndings(text);
        if (auto it = map.find(std::string_view(normalized)); it != map.end() && !it->second.empty() && it->second != normalized) {
            return it->second;
        }
        return std::nullopt;
    }

    size_t getTranslationCount(Language language) {
        std::shared_lock lock(apiMutex);
        auto it = apiStrings.find(language);
        return it != apiStrings.end() ? it->second.size() : 0;
    }

    const char* getTranslation(const char* id, Language language) {
        if (!id) {
            return "";
        }

        std::shared_lock lock(apiMutex);
        auto langIt = apiStrings.find(language);
        if (langIt == apiStrings.end()) {
            return id;
        }

        auto const& map = langIt->second;
        std::string_view sv(id);
        if (sv.find('\r') == std::string_view::npos) {
            if (auto it = map.find(sv); it != map.end() && !it->second.empty()) {
                return it->second.c_str();
            }
            return id;
        }

        auto normalized = normalizeLineEndings(sv);
        if (auto it = map.find(std::string_view(normalized)); it != map.end() && !it->second.empty()) {
            return it->second.c_str();
        }
        return id;
    }

    void addTranslations(const char* id, std::initializer_list<std::pair<Language, const char*>> translations) {
        for(auto& translation : translations) {
            addTranslation(id, translation.first, translation.second);
        }
    }

    void addTranslationsFromFile(Language language, std::filesystem::path pathToJson) {
        auto json = gdlutils::loadJson(asp::fs::Path::fromStdPath(pathToJson));
        if (!json.is_object()) {
            return;
        }

        std::unique_lock lock(apiMutex);
        auto& map = apiStrings[language];
        map.reserve(map.size() + json.size());

        for (auto const& [rawKey, rawVal] : json.items()) {
            if (!rawVal.is_string()) {
                continue;
            }
            auto val = rawVal.get<std::string>();
            if (val.empty()) {
                continue;
            }
            auto key = normalizeLineEndings(rawKey);
            if (!key.empty()) {
                map[std::move(key)] = std::move(val);
            }
        }
    }
#if !defined(GEODE_IS_WINDOWS64)
    bool patchCString(uintptr_t, const char*) {
        return false;
    }

    bool patchStdString(uintptr_t, std::string const&) {
        return false;
    }

    bool patchString(const uintptr_t, const char*) {
        return false;
    }
#endif
};

const char* operator""_gdl(const char* str, size_t size) {
    return gdl::getTranslation(str, gdl::getCurrentLanguage());
}