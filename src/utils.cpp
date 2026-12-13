#include "utils.hpp"
#include <asp/fs/fs.hpp>
#include <Geode/Geode.hpp>
#include <Geode/utils/file.hpp>

using namespace geode::prelude;

json gdlutils::loadJson(asp::fs::PathView path) {
    auto content = file::readString(path);
    if (!content) {
        log::error("Failed to open json \"{}\": {}", path, content.unwrapErr());
        return nullptr;
    }

    try {
        return nlohmann::json::parse(*content);
    } catch (...) {
        log::error("Failed to parse json \"{}\". Please check the file for mistakes.", path);
        return nullptr;
    }
}

std::string gdlutils::pathWithQuality(asp::fs::PathView path) {
    auto quality = CCDirector::get()->getLoadedTextureQuality();

    auto parent = path.parent();
    auto stem = path.stem().value_or("");
    auto ext = path.extension().value_or("");
    auto base = parent ? (*parent / stem) : asp::fs::Path(stem);
    auto dotExt = ext.empty() ? std::string() : fmt::format(".{}", ext);

    std::string candidate;
    switch (quality) {
        case TextureQuality::kTextureQualityMedium:
            candidate = fmt::format("{}-hd{}", base.string(), dotExt);
            break;
        case TextureQuality::kTextureQualityHigh:
            candidate = fmt::format("{}-uhd{}", base.string(), dotExt);
            break;
        default:
            return std::string(path.view());
    }

    if (asp::fs::exists(candidate)) {
        return candidate;
    }

    if (auto* fileUtils = CCFileUtils::sharedFileUtils()) {
        auto resolved = fileUtils->fullPathForFilename(candidate.c_str(), false);
        if (!resolved.empty() && (asp::fs::exists(resolved) || fileUtils->isFileExist(resolved))) {
            return resolved;
        }
    }

    return std::string(path.view());
}

void gdlutils::reloadAll() {
	CCDirector::sharedDirector()->updateContentScale(CCDirector::get()->getLoadedTextureQuality());

	auto gameManager = GameManager::sharedState();
	// gameManager->setQuality(CCDirector::get()->getLoadedTextureQuality());
	CCTexture2D::setDefaultAlphaPixelFormat(kCCTexture2DPixelFormat_RGBA4444);
	gameManager->reloadAll(false, false, true);
}

ModRM gdlutils::decodeModRM(uint8_t modrm){
    ModRM ret;

    // ModRM 
    // Mod (2 bits) | Reg (3 bits) | RM (3 bits)
    // Firstly we need mod to recognize size of instuction

    switch(modrm >> 6) {
        case 0b00:
        case 0b11: ret.size = 2; break;
        case 0b01: ret.size = 3; break;
        case 0b10: ret.size = 4; break;
    }
    
    ret.reg = (modrm >> 2) & 0b00000111;

    return ret;
}