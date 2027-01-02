//
// Created by LENOVO on 01-01-2027.
//
#include "level/BossTextureManager.h"
#include "utils/utils.h"
#include <SDL3_image/SDL_image.h>
#include <algorithm>
#include <chrono>

void BossTextureManager::upload(SDL_Renderer* r, int index, SDL_Surface* surface) {
    SDL_Texture* t = surface ? SDL_CreateTextureFromSurface(r, surface) : nullptr;   // render thread only
    if (surface) SDL_DestroySurface(surface);
    if (t) SDL_SetTextureScaleMode(t, SDL_SCALEMODE_NEAREST);
    else LOGE("boss page failed: %s", m_files[index].c_str());
    m_textures[index] = t;                                   // a failure is remembered, not retried every frame
}

void BossTextureManager::finishPending(SDL_Renderer* r) {
    if (m_pendingIndex < 0) return;
    upload(r, m_pendingIndex, m_pending.get());
    m_pendingIndex = -1;
}

SDL_Texture* BossTextureManager::page(SDL_Renderer* r, int index) {
    if (index < 0 || index >= (int)m_files.size()) return nullptr;
    if (index == m_pendingIndex) finishPending(r);
    if (!m_textures.count(index)) upload(r, index, IMG_Load(m_files[index].c_str()));
    return m_textures[index];
}

void BossTextureManager::update(SDL_Renderer* r, const std::vector<int>& current, const std::vector<int>& upcoming) {
    auto wanted = [&](int i) {
        return std::find(current.begin(), current.end(), i) != current.end()
               || std::find(upcoming.begin(), upcoming.end(), i) != upcoming.end();
    };
    for (auto it = m_textures.begin(); it != m_textures.end();) {
        if (wanted(it->first)) { ++it; continue; }
        if (it->second) SDL_DestroyTexture(it->second);
        it = m_textures.erase(it);
    }
    if (m_pendingIndex >= 0) {
        if (m_pending.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        finishPending(r);
    }
    for (const std::vector<int>* list : {&current, &upcoming}) {
        for (int i : *list) {
            if (i < 0 || i >= (int)m_files.size() || m_textures.count(i)) continue;
            m_pendingIndex = i;                              // one decode at a time, off the main thread
            m_pending = std::async(std::launch::async, [file = m_files[i]] { return IMG_Load(file.c_str()); });
            return;
        }
    }
    if (m_textures.size() != m_lastCount) {
        m_lastCount = m_textures.size();
        float bytes = 0.0f;
        for (auto& p : m_textures) { float w = 0, h = 0; if (p.second) SDL_GetTextureSize(p.second, &w, &h); bytes += w * h * 4.0f; }
        LOGI("boss pages resident: %d (%.0f MB)", (int)m_textures.size(), bytes / 1000000.0f);
    }
}

SDL_Texture* BossTextureManager::canvas(SDL_Renderer* r, int slot, int w, int h) {
    SDL_Texture*& t = m_canvases[slot];
    if (!t) {
        t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
        if (t) { SDL_SetTextureScaleMode(t, SDL_SCALEMODE_NEAREST); SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND); }
    }
    return t;
}

void BossTextureManager::clear() {
    for (auto& p : m_canvases) if (p.second) SDL_DestroyTexture(p.second);
    m_canvases.clear();
    if (m_pendingIndex >= 0) { if (SDL_Surface* s = m_pending.get()) SDL_DestroySurface(s); m_pendingIndex = -1; }
    for (auto& p : m_textures) if (p.second) SDL_DestroyTexture(p.second);
    m_textures.clear();
    m_lastCount = 0;
}
