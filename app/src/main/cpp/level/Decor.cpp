//
// Created by LENOVO on 23-12-2026.
//
#include "Decor.h"
#include <algorithm>
#include <cmath>
#include "engine/Engine.h"
#include "utils/Camera.h"
#include "utils/Cull.h"
#include <SDL3_image/SDL_image.h>

namespace {
    constexpr float FRAME_S = 0.04f;          // 40 ms per animation cell

    struct Relic { const char* id; int tx, ty, tw, th; bool monument, ambient, breakActive; };
#include "level/DecorRelics.inl"

    const Relic* relicsForKit(const char* kit, const char*& folder) {
        struct Map { const char* kit; const char* folder; const Relic* set; };
        static const Map maps[] = {
                {"moss", "moss", k_moss}, {"woods", "forest", k_forest}, {"meadows", "meadows", k_meadows}, {"shaft", "wooden_shaft", k_wooden_shaft},
                {"mountain", "mountain", k_mountain}, {"peak_early", "peak", k_peak}, {"peak_boss", "peak", k_peak},
                {"stone", "stone_cave", k_stone_cave}, {"plains", "plains", k_plains}, {"sunflower", "plains", k_plains}};
        for (const Map& m : maps) if (SDL_strcmp(m.kit, kit) == 0) { folder = m.folder; return m.set; }
        return nullptr;
    }
}

void DecorBuilder::init(const std::vector<Decor>& decor, const std::string& artSet) {
    freeTextures();
    m_decor = decor;
    const char* folder = nullptr;
    const Relic* relics = relicsForKit(artSet.c_str(), folder);
    m_relics = relics;
    m_relicDir = relics ? std::string("Relics/") + folder + "/" : "";
    for (Decor& d : m_decor) {
        if (relics) {
            const Relic& r = relics[d.variant];
            d.monument = r.monument;
            // cell anchor (64,120) = bottom centre of the old 64px box
            const float ax = d.x + DECOR_SIZE * 0.5f, ay = d.y + DECOR_SIZE;
            const float left = d.flip ? 64.0f - (float)(r.tx + r.tw) : (float)r.tx - 64.0f;
            d.box = {ax + left * RELIC_SCALE, ay + ((float)r.ty - 120.0f) * RELIC_SCALE,
                     (float)r.tw * RELIC_SCALE, (float)r.th * RELIC_SCALE};
        }
        // props break by default, monuments do not; the level line can override either
        d.breakable = d.breakOverride < 0 ? !d.monument : d.breakOverride == 1;
    }
}

int DecorBuilder::breakTouching(const SDL_FRect& box, float& hitX, float& hitY) {
    if(box.w <= 0.0f || box.h <= 0.0f) return 0;
    int count = 0;
    for(Decor& d : m_decor){
        if(d.broken || !d.breakable) continue;
        const SDL_FRect r = hitBox(d);
        if(!SDL_HasRectIntersectionFloat(&box, &r)) continue;
        d.broken = true;
        d.brokeActive = d.state == Decor::State::AWAKEN || d.state == Decor::State::ACTIVE;
        d.state = Decor::State::BREAKING;
        d.t = 0.0f;
        d.inRange = false;
        hitX = r.x + r.w * 0.5f;
        hitY = r.y + r.h * 0.5f;
        ++count;
    }
    return count;
}

void DecorBuilder::setPlayer(const SDL_FRect& player) {
    for(Decor& d : m_decor){
        if(!d.monument || d.broken) continue;
        const bool awake = d.state == Decor::State::AWAKEN || d.state == Decor::State::ACTIVE;
        const float dx = (player.x + player.w * 0.5f) - (d.box.x + d.box.w * 0.5f);
        const float dy = (player.y + player.h * 0.5f) - (d.box.y + d.box.h * 0.5f);
        const float radius = RELIC_WAKE_RADIUS + (awake ? RELIC_SLEEP_EXTRA : 0.0f);
        d.inRange = dx * dx + dy * dy <= radius * radius;
        if(d.inRange != awake){
            d.state = d.inRange ? Decor::State::AWAKEN : Decor::State::IDLE;
            d.t = 0.0f;
        }
    }
}

SDL_Texture* DecorBuilder::relicTexture(SDL_Renderer* r, const char* id, const char* sheet) {
    const std::string path = m_relicDir + id + "/" + sheet + ".png";
    auto it = m_tex.find(path);
    if(it == m_tex.end()){
        SDL_Texture* t = IMG_LoadTexture(r, path.c_str());
        if(t) SDL_SetTextureScaleMode(t, SDL_SCALEMODE_NEAREST);
        it = m_tex.emplace(path, t).first;
    }
    return it->second;
}

void DecorBuilder::freeTextures() {
    for(auto& p : m_tex) if(p.second) SDL_DestroyTexture(p.second);
    m_tex.clear();
}

void DecorBuilder::renderRelic(SDL_Renderer* renderer, const Decor& d, float camX, float camY) {
    const Relic& r = static_cast<const Relic*>(m_relics)[d.variant];
    const char* sheet = "idle"; int cols = 1, frames = 1; bool loop = true; float t = d.t;
    switch(d.state){
        case Decor::State::IDLE:     if(r.ambient){ sheet = "ambient"; cols = 8; frames = 32; t = m_time; } break;
        case Decor::State::AWAKEN:   sheet = "awaken"; cols = 6; frames = 12; loop = false; break;
        case Decor::State::ACTIVE:   sheet = "active"; cols = 8; frames = 32; break;
        case Decor::State::BREAKING: sheet = (d.brokeActive && r.breakActive) ? "break_active" : "break"; cols = 8; frames = 32; loop = false; break;
        case Decor::State::BROKEN:   sheet = "broken"; break;
    }
    SDL_Texture* tex = relicTexture(renderer, r.id, sheet);
    if(!tex) return;
    int f = static_cast<int>(t / FRAME_S);
    f = loop ? f % frames : std::min(f, frames - 1);
    const SDL_FRect src{128.0f * (f % cols), 128.0f * (f / cols), 128.0f, 128.0f};
    const float ax = d.x + DECOR_SIZE * 0.5f - camX, ay = d.y + DECOR_SIZE - camY;
    const SDL_FRect dst{ax - 64.0f * RELIC_SCALE, ay - 120.0f * RELIC_SCALE, 128.0f * RELIC_SCALE, 128.0f * RELIC_SCALE};
    SDL_RenderTextureRotated(renderer, tex, &src, &dst, 0.0, nullptr, d.flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
}

void DecorBuilder::update(float dt) {
    m_time += dt;
    for(Decor& d : m_decor){
        d.t += dt;
        if(d.state == Decor::State::AWAKEN && d.t >= 12 * FRAME_S){ d.state = Decor::State::ACTIVE; d.t = 0.0f; }
        else if(d.state == Decor::State::BREAKING && d.t >= 32 * FRAME_S){ d.state = Decor::State::BROKEN; d.t = 0.0f; }
    }
}

void DecorBuilder::render(SDL_Renderer* renderer) {
    if(!m_relics) return;
    const Cull::View v = Cull::world();
    for(const Decor& d : m_decor)
        if(Cull::hit(v, d.x - 160.0f, d.y - 280.0f, 384.0f, 384.0f)) renderRelic(renderer, d, v.x, v.y);
}
