#include "level/BackGroundBuilder.h"
#include "utils/utils.h"
#include "utils/Camera.h"
#include <SDL3_image/SDL_image.h>
#include <algorithm>
#include <cmath>

SDL_Texture* LayerTextures::get(SDL_Renderer* r, const std::string& file) {
    auto it = m_tex.find(file);
    if (it == m_tex.end()) {
        SDL_Texture* t = IMG_LoadTexture(r, file.c_str());          // relative paths read from the APK assets
        if (t) SDL_SetTextureScaleMode(t, SDL_SCALEMODE_NEAREST);
        else LOGI("layer texture missing: %s", file.c_str());
        it = m_tex.emplace(file, t).first;                          // a missing file is remembered too
    }
    return it->second;
}

void LayerTextures::clear() {
    for (auto& p : m_tex) if (p.second) SDL_DestroyTexture(p.second);
    m_tex.clear();
}

void drawLayer(SDL_Renderer* renderer, const BackGroundElement& e, LayerTextures& textures, bool bossPhase2) {
    const float camX = std::round(Camera::getInstance().getCamera().x);
    const float camY = std::round(Camera::getInstance().getCamera().y);
    constexpr float SCREEN_W = 1600.0f, SCREEN_H = 720.0f;

    float alpha = 1.0f;
    if (e.fadeDistance > 0.0f) alpha = 1.0f - std::clamp((e.fadeFromCamY - camY) / e.fadeDistance, 0.0f, 1.0f);
    if (alpha <= 0.0f) return;

    const float y = e.rect.y - camY * e.parallaxFloatY
                    + e.bob * std::sin((float)(SDL_GetTicks() % 3600000u) * 0.001f * 1.5707963f);
    if (y >= SCREEN_H || (y + e.rect.h <= 0.0f && !e.mirrorUp)) return;

    SDL_Texture* tex = textures.get(renderer, (bossPhase2 && !e.boss2File.empty()) ? e.boss2File : e.file);
    if (!tex) return;
    float texW = 0.0f, texH = 0.0f;
    SDL_GetTextureSize(tex, &texW, &texH);

    SDL_FRect src{e.cropX, e.cropY, e.cropW > 0.0f ? e.cropW : texW, e.cropH > 0.0f ? e.cropH : texH};
    if (e.frames > 1) {
        const int rows = (e.frames + e.cols - 1) / e.cols;
        const int f = (int)((SDL_GetTicks() / (Uint64)std::max(1, e.frameMs)) % (Uint64)e.frames);
        src.w = texW / (float)e.cols;
        src.h = texH / (float)rows;
        src.x = src.w * (float)(f % e.cols);
        src.y = src.h * (float)(f / e.cols);
    }
    if (e.travelRows > 0) {
        const float climbed = e.travelDistance > 0.0f
                              ? std::clamp((e.travelFromCamY - camY) / e.travelDistance, 0.0f, 1.0f) : 0.0f;
        src.y = std::round((1.0f - climbed) * (float)e.travelRows);
        src.h = 288.0f;
    }

    float left = e.rect.x - camX * e.parallaxFloatX;
    if (e.drift != 0.0f && e.repeat > 0.0f)
        left += std::fmod(e.drift * (float)(SDL_GetTicks() % 3600000u) * 0.001f, e.repeat);
    if (e.repeat > 0.0f) {
        left = std::fmod(std::round(left), e.repeat);
        if (left > 0.0f) left -= e.repeat;
    }

    SDL_SetTextureAlphaModFloat(tex, alpha);
    for (; left < SCREEN_W; left += e.repeat) {
        const SDL_FRect dst{std::floor(left), std::round(y), std::ceil(e.rect.w), std::ceil(e.rect.h)};
        if (dst.x + dst.w > 0.0f) {
            SDL_RenderTexture(renderer, tex, &src, &dst);
            if (e.mirrorUp && dst.y > 0.0f) {
                const float rows = std::min(src.h, std::ceil(dst.y * src.h / dst.h));
                const SDL_FRect from{src.x, src.y, src.w, rows};
                const SDL_FRect up{dst.x, dst.y - rows * dst.h / src.h, dst.w, rows * dst.h / src.h};
                SDL_RenderTextureRotated(renderer, tex, &from, &up, 0.0, nullptr, SDL_FLIP_VERTICAL);
            }
        }
        if (e.repeat <= 0.0f) break;
    }
}

void BackGroundBuilder::init(const std::vector<BackGroundElement>& elements) {
    m_textures.clear();
    m_elements = elements;
}

void BackGroundBuilder::render(SDL_Renderer* renderer, bool bossPhase2) {
    for (const auto& element : m_elements)
        if (!element.overTerrain) drawLayer(renderer, element, m_textures, bossPhase2);
    shade(renderer);
}

void BackGroundBuilder::renderOverTerrain(SDL_Renderer* renderer) {
    for (const auto& element : m_elements)
        if (element.overTerrain) drawLayer(renderer, element, m_textures, false);
}

void BackGroundBuilder::shade(SDL_Renderer* renderer) const {
    const float climbed = m_shadeCam - std::round(Camera::getInstance().getCamera().y);
    if (m_shadeY1 <= m_shadeY0 || climbed <= 0.0f) return;
    const float a = 0.92f * std::min(climbed / 160.0f, 1.0f);
    const SDL_FColor none{0.07f, 0.08f, 0.11f, 0.0f}, dark{0.07f, 0.08f, 0.11f, a};
    const SDL_Vertex q[] = {{{0, m_shadeY0}, none, {0, 0}}, {{1600, m_shadeY0}, none, {0, 0}},
                            {{1600, m_shadeY1}, dark, {0, 0}}, {{0, m_shadeY1}, dark, {0, 0}},
                            {{0, 720}, dark, {0, 0}}, {{1600, 720}, dark, {0, 0}}};
    const int idx[] = {0, 1, 2, 0, 2, 3, 3, 2, 5, 3, 5, 4};
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(renderer, nullptr, q, 6, idx, m_shadeY1 < 720.0f ? 12 : 6);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}
