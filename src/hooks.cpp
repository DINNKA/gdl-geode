#include <Geode/Geode.hpp>
#include <asp/fs/fs.hpp>
#include <Geode/binding/CCTextInputNode.hpp>
#include <Geode/modify/MultilineBitmapFont.hpp>
#include <Geode/modify/CCLabelBMFont.hpp>
#include <Geode/modify/CCTextureCache.hpp>
#include <Geode/modify/LoadingLayer.hpp>
#include <Geode/modify/TextArea.hpp>
#include <Geode/modify/ButtonSprite.hpp>

#include "utils.hpp"
#include <utf8.h>
#include <algorithm>
#include <mutex>
#include <optional>
#include <regex>
#include <unordered_set>
#include "api.hpp"

using namespace geode::prelude;

namespace {
    struct ModFontPair {
        std::string fntPath;
        std::string pngPath;
        std::string atlasName;
    };

    thread_local ModFontPair const* t_activeFontPair = nullptr;
    thread_local bool t_inTranslation = false;

    struct ScopedTranslationGuard {
        bool active;
        ScopedTranslationGuard() : active(!t_inTranslation) {
            if (active) {
                t_inTranslation = true;
            }
        }
        ~ScopedTranslationGuard() {
            if (active) {
                t_inTranslation = false;
            }
        }
    };

    bool isProtectedNodeID(std::string_view id) {
        return id == "creator-name"
            || id == "level-name"
            || id == "username-button"
            || id == "song-name-label"
            || id == "artist-label"
            || id == "author-name"
            || id == "player-name";
    }

    bool shouldSkipNodeTranslation(CCNode* node) {
        if (!node) {
            return false;
        }
        if (typeinfo_cast<CCTextInputNode*>(node) || isProtectedNodeID(node->getID())) {
            return true;
        }
        if (auto* parent = node->getParent()) {
            if (typeinfo_cast<CCTextInputNode*>(parent) || isProtectedNodeID(parent->getID())) {
                return true;
            }
        }
        return false;
    }

    struct ScopedFontPair {
        ModFontPair pair;
        ModFontPair const* prev;

        explicit ScopedFontPair(ModFontPair p) : pair(std::move(p)), prev(t_activeFontPair) {
            t_activeFontPair = &pair;
        }

        ~ScopedFontPair() {
            t_activeFontPair = prev;
        }
    };

    std::string_view filenameFromPath(std::string_view path) {
        auto pos = path.find_last_of("/\\");
        return (pos == std::string_view::npos) ? path : path.substr(pos + 1);
    }

    bool isGeodeLoaderAsset(std::string_view path) {
        return path.starts_with("geode.loader/") || path.starts_with("geode.loader\\");
    }

    bool isChatFontAsset(std::string_view path) {
        return filenameFromPath(path).starts_with("chatFont");
    }

    bool isFontAtlasPng(std::string_view path) {
        if (!path.ends_with(".png")) {
            return false;
        }
        auto file = filenameFromPath(path);
        return file.starts_with("chatFont")
            || file.starts_with("bigFont")
            || file.starts_with("goldFont")
            || file.starts_with("gjFont");
    }

    std::string toCocosPath(asp::fs::PathView absPath) {
#ifdef GEODE_IS_WINDOWS
        auto pathStr = asp::fs::Path(absPath).lexicallyProximate(dirs::getGameDir()).string();
#else
        auto pathStr = std::string(absPath.view());
#endif
        std::replace(pathStr.begin(), pathStr.end(), '\\', '/');
        return pathStr;
    }

    std::optional<ModFontPair> resolveModFontPair(char const* font) {
        if (!font || !*font || isGeodeLoaderAsset(font) || isChatFontAsset(font)) {
            return std::nullopt;
        }

        auto baseFnt = Mod::get()->getResourcesDir() / font;
        if (!baseFnt.exists()) {
            return std::nullopt;
        }

        auto fntAbs = gdlutils::pathWithQuality(baseFnt);
        if (fntAbs.empty() || !asp::fs::exists(fntAbs)) {
            return std::nullopt;
        }

        auto pngAbs = asp::fs::Path(fntAbs).withExtension("png");
        if (!pngAbs.exists()) {
            return std::nullopt;
        }

        ModFontPair pair{
            .fntPath = toCocosPath(fntAbs),
            .pngPath = toCocosPath(pngAbs),
            .atlasName = std::string(filenameFromPath(pngAbs.view())),
        };

        auto fname = filenameFromPath(pair.fntPath);
        if (fname.starts_with("bigFont") || fname.starts_with("goldFont")) {
            static std::mutex s_logMutex;
            static std::unordered_set<std::string> s_loggedFonts;
            std::lock_guard lock(s_logMutex);
            if (s_loggedFonts.insert(pair.fntPath).second) {
                log::info("Loaded mod font pair: {} -> {}", pair.fntPath, pair.pngPath);
            }
        }

        return pair;
    }
}

class $modify(MultilineBitmapFont) {
    struct Fields {
        float m_textScale;
        std::string m_fontName;
        float m_maxWidth;
    };

    std::string readColorInfo(std::string s) {
        std::string str2;
        for (auto it = s.begin(); it != s.end();) {
            auto cp = utf8::next(it, s.end());
            str2 += (cp < 0x80) ? static_cast<char>(cp) : 'W';
        }

        return MultilineBitmapFont::readColorInfo(str2);
    }

    bool initWithFont(char const* p0, std::string p1, float p2, float p3, cocos2d::CCPoint p4, int p5, bool colorsDisabled, bool p7, int p8, float p9) {
        if (!t_inTranslation && (!p0 || !isGeodeLoaderAsset(p0)) && !shouldSkipNodeTranslation(this)) {
            if (auto translated = gdl::tryTranslate(p1)) {
                p1 = std::move(*translated);
            }
        }
        ScopedTranslationGuard translationGuard;

        m_fields->m_textScale = p2;
        m_fields->m_fontName = p0 ? p0 : "";
        m_fields->m_maxWidth = p3;

        auto notags = std::regex_replace(p1, std::regex("(<c.>)|(<\\/c>)|(<d...>)|(<s...>)|(<\\/s>)|(<i...>)|(<\\/i>)"), "");
        if (!MultilineBitmapFont::initWithFont(p0, notags, p2, p3, p4, p5, true, p7, p8, p9))
            return false;

        if (!colorsDisabled && m_characters) {
            m_specialDescriptors = CCArray::create();
            m_specialDescriptors->retain();

            MultilineBitmapFont::readColorInfo(p1);

            auto charCount = static_cast<int>(m_characters->count());
            for (auto tag : CCArrayExt<TextStyleSection*>(m_specialDescriptors)) {
                if (!tag)
                    continue;

                if (tag->m_endIndex == -1 && tag->m_styleType == TextStyleType::Delayed) {
                    if (tag->m_startIndex >= 0 && tag->m_startIndex < charCount) {
                        if (auto child = static_cast<CCFontSprite*>(m_characters->objectAtIndex(tag->m_startIndex))) {
                            child->m_fDelay = tag->m_delay;
                        }
                    }
                } else {
                    for (int j = tag->m_startIndex; j <= tag->m_endIndex; j++) {
                        if (j < 0 || j >= charCount)
                            continue;

                        auto child = static_cast<CCFontSprite*>(m_characters->objectAtIndex(j));
                        if (!child)
                            continue;

                        switch (tag->m_styleType) {
                        case TextStyleType::Colored: {
                            child->setColor(tag->m_color);
                        } break;
                        case TextStyleType::Instant: {
                            child->m_bUseInstant = true;
                            child->m_fInstantTime = tag->m_instantTime;
                        } break;
                        case TextStyleType::Shake: {
                            child->m_nShakeIndex = j;
                            child->m_fShakeIntensity = static_cast<float>(tag->m_shakeIntensity);
                            child->m_fShakesPerSecond = tag->m_shakesPerSecond <= 0 ? 0.0f : 1.0f / tag->m_shakesPerSecond;
                        } break;
                        default:
                            break;
                        }
                    }
                }
            }

            m_specialDescriptors->release();
            m_specialDescriptors = nullptr;
        }

        return true;
    }

    std::string stringWithMaxWidth(std::string p0, float scale, float scaledW) {
        auto width = m_fields->m_maxWidth;

        std::string str = std::move(p0);
        if (auto pos = str.find('\n'); pos != std::string::npos) {
            str = str.substr(0, pos);
        }

        auto lbl = CCLabelBMFont::create("", m_fields->m_fontName.c_str());
        lbl->setScale(m_fields->m_textScale);

        ScopedTranslationGuard translationGuard;
        bool overflown = false;
        std::string current;
        for (auto it = str.begin(); it < str.end();) {
            auto cp = utf8::next(it, str.end());
            utf8::append(cp, current);

            lbl->setString(current.c_str());
            if (lbl->getScaledContentSize().width > width) {
                overflown = true;
                break;
            }
        }

        if (overflown) {
            if (auto pos = current.rfind(' '); pos != std::string::npos) {
                current.erase(current.begin() + pos, current.end());
            }
        } else {
            current += " ";
        }

        return current;
    }
};

class $modify(CCTextureCache) {
    cocos2d::CCTexture2D* addImage(const char* name, bool idk) {
        if (name && *name && !isGeodeLoaderAsset(name)) {
            if (t_activeFontPair && filenameFromPath(name) == t_activeFontPair->atlasName) {
                return CCTextureCache::addImage(t_activeFontPair->pngPath.c_str(), idk);
            }

            if (!isFontAtlasPng(name)) {
                auto newName = Mod::get()->getResourcesDir() / name;

                if (newName.exists()) {
                    return CCTextureCache::addImage(toCocosPath(newName).c_str(), idk);
                }
            }
        }

        return CCTextureCache::addImage(name, idk);
    }
};

class $modify(CCLabelBMFont) {
    using CCLabelBMFont::setString;

    bool initWithString(char const* str, char const* font, float a3, cocos2d::CCTextAlignment a4, cocos2d::CCPoint a5) {
        std::optional<std::string> translated;
        if (!t_inTranslation && str && *str && (!font || !isGeodeLoaderAsset(font)) && !shouldSkipNodeTranslation(this)) {
            translated = gdl::tryTranslate(str);
        }
        ScopedTranslationGuard translationGuard;
        const char* finalStr = translated ? translated->c_str() : str;

        if (auto pair = resolveModFontPair(font)) {
            ScopedFontPair scope(std::move(*pair));
            return CCLabelBMFont::initWithString(finalStr, scope.pair.fntPath.c_str(), a3, a4, a5);
        }

        return CCLabelBMFont::initWithString(finalStr, font, a3, a4, a5);
    }

    void setString(char const* newString) {
        std::optional<std::string> translated;
        auto fnt = this->getFntFile();
        if (!t_inTranslation && newString && *newString && (!fnt || !isGeodeLoaderAsset(fnt)) && !shouldSkipNodeTranslation(this)) {
            translated = gdl::tryTranslate(newString);
        }
        ScopedTranslationGuard translationGuard;
        CCLabelBMFont::setString(translated ? translated->c_str() : newString);
    }

    void setString(char const* newString, bool needUpdateLabel) {
        std::optional<std::string> translated;
        auto fnt = this->getFntFile();
        if (!t_inTranslation && newString && *newString && (!fnt || !isGeodeLoaderAsset(fnt)) && !shouldSkipNodeTranslation(this)) {
            translated = gdl::tryTranslate(newString);
        }
        ScopedTranslationGuard translationGuard;
        CCLabelBMFont::setString(translated ? translated->c_str() : newString, needUpdateLabel);
    }

    void setFntFile(char const* fntFile) {
        if (auto pair = resolveModFontPair(fntFile)) {
            ScopedFontPair scope(std::move(*pair));
            CCLabelBMFont::setFntFile(scope.pair.fntPath.c_str());
            return;
        }

        CCLabelBMFont::setFntFile(fntFile);
    }
};

class $modify(TextArea) {
    static TextArea* create(std::string str, char const* font, float scale, float width, cocos2d::CCPoint anchor, float lineHeight, bool disableColor, int maxEmoji) {
        if (!t_inTranslation && (!font || !isGeodeLoaderAsset(font))) {
            if (auto translated = gdl::tryTranslate(str)) {
                str = std::move(*translated);
            }
        }
        ScopedTranslationGuard translationGuard;
        return TextArea::create(std::move(str), font, scale, width, anchor, lineHeight, disableColor, maxEmoji);
    }

    void setString(std::string text) {
        if (!t_inTranslation && !isGeodeLoaderAsset(this->m_fontFile) && !shouldSkipNodeTranslation(this)) {
            if (auto translated = gdl::tryTranslate(text)) {
                text = std::move(*translated);
            }
        }
        ScopedTranslationGuard translationGuard;
        TextArea::setString(std::move(text));
    }
};

class $modify(ButtonSprite) {
    bool init(char const* caption, int width, int minWidth, float scale, bool absolute, char const* font, char const* bg, float height) {
        std::optional<std::string> translated;
        if (!t_inTranslation && caption && *caption && (!font || !isGeodeLoaderAsset(font)) && !shouldSkipNodeTranslation(this)) {
            translated = gdl::tryTranslate(caption);
        }
        ScopedTranslationGuard translationGuard;
        return ButtonSprite::init(translated ? translated->c_str() : caption, width, minWidth, scale, absolute, font, bg, height);
    }

    void setString(char const* text) {
        std::optional<std::string> translated;
        const char* fnt = this->m_label ? this->m_label->getFntFile() : nullptr;
        if (!t_inTranslation && text && *text && (!fnt || !isGeodeLoaderAsset(fnt)) && !shouldSkipNodeTranslation(this)) {
            translated = gdl::tryTranslate(text);
        }
        ScopedTranslationGuard translationGuard;
        ButtonSprite::setString(translated ? translated->c_str() : text);
    }
};

class $modify(LoadingLayer){
    void loadAssets(){
        log::debug("load step {}", this->m_loadStep);
        if(this->m_loadStep == 11 && gdl::getCurrentLanguage() != gdl::GDL_ENGLISH){
            auto plist = Mod::get()->getResourcesDir() / fmt::format("GDL_TranslatedFrames-{}.plist", gdl::getLanguageCodename(gdl::getCurrentLanguage()));
            auto png = Mod::get()->getResourcesDir() / fmt::format("GDL_TranslatedFrames-{}.png", gdl::getLanguageCodename(gdl::getCurrentLanguage()));

            auto plistPath = gdlutils::pathWithQuality(plist);
            auto pngPath = gdlutils::pathWithQuality(png);

            auto plistSize = asp::fs::fileSize(plistPath);
            if (plistPath.empty() || !asp::fs::exists(plistPath) || !plistSize || *plistSize == 0) {
                log::warn("Skipping translated sprite frames: plist \"{}\" does not exist or is empty", plistPath);
            } else {
                auto* spriteFrameCache = CCSpriteFrameCache::sharedSpriteFrameCache();
                spriteFrameCache->removeSpriteFramesFromFile(plistPath.c_str());

                auto* texture = (!pngPath.empty() && asp::fs::exists(pngPath))
                    ? CCTextureCache::sharedTextureCache()->addImage(pngPath.c_str(), false)
                    : nullptr;
                if (texture) {
                    spriteFrameCache->addSpriteFramesWithFile(plistPath.c_str(), texture);
                } else {
                    log::warn("Skipping addSpriteFramesWithFile for \"{}\": texture \"{}\" failed to load or does not exist", plistPath, pngPath);
                }
            }
        }

        LoadingLayer::loadAssets();
    }
};

#ifdef GEODE_IS_WINDOWS

// TODO(2.2091): verify address/behavior - raw GD 2.2074 address 0x3cca0 for std::string::assign
#if 0
void (__thiscall* gd_string_assign_o)(void* self, char* src, size_t len);
void gd_string_assign_hk(void* self, char* src, size_t len) {
    gd_string_assign_o(self, src, strlen(src));
}
#endif

#endif

$execute {
#ifdef GEODE_IS_WINDOWS
    // TODO(2.2091): verify address/behavior - raw GD 2.2074 address 0x3cca0 (disabled until verified for 2.2091)
#if 0
    constexpr auto GD_STR_ASSIGN_ADDR = 0x3cca0;
    gd_string_assign_o = reinterpret_cast<void(__thiscall*)(void* self, char* src, size_t len)>(base::get() + GD_STR_ASSIGN_ADDR);
    if (auto err = Mod::get()->hook((void*)(base::get() + GD_STR_ASSIGN_ADDR), gd_string_assign_hk, "std::string::assign", tulip::hook::TulipConvention::Thiscall).err()) {
        log::error("Failed to hook std::string::assign because of: {}", *err);
    }
#endif
#endif
}