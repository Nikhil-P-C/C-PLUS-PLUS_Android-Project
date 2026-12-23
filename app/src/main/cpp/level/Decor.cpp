//
// Created by LENOVO on 23-12-2026.
//
#include "Decor.h"
#include <algorithm>
#include "engine/Engine.h"
#include "utils/Camera.h"
#include "utils/Cull.h"

namespace {
    constexpr float SHARD_LIFE    = 0.55f;    // seconds
    constexpr float SHARD_GRAVITY = 1400.0f;  // px/s^2
}

void DecorBuilder::init(const std::vector<Decor>& decor, DecorSet set) {
    m_decor = decor;
    m_shards.clear();
    m_row = (set == DecorSet::AUTO) ? 0 : static_cast<int>(set);
}

int DecorBuilder::breakTouching(const SDL_FRect& box, float& hitX, float& hitY) {
    if(box.w <= 0.0f || box.h <= 0.0f) return 0;
    int count = 0;
    for(Decor& d : m_decor){
        if(d.broken) continue;
        const SDL_FRect r = hitBox(d);
        if(!SDL_HasRectIntersectionFloat(&box, &r)) continue;
        d.broken = true;
        hitX = r.x + r.w * 0.5f;
        hitY = r.y + r.h * 0.5f;
        spawnShards(d);
        ++count;
    }
    return count;
}

// the prop falls apart into its own four quarters
void DecorBuilder::spawnShards(const Decor& d) {
    const float half = DECOR_CELL * 0.5f;
    const float out  = DECOR_SIZE * 0.5f;
    for(int i = 0; i < 4; ++i){
        const int col = i % 2, row = i / 2;
        const int dstCol = d.flip ? 1 - col : col;
        const float side = dstCol == 0 ? -1.0f : 1.0f;
        m_shards.push_back({
                                   {d.variant * DECOR_CELL + col * half, m_row * DECOR_CELL + row * half, half, half},
                                   d.x + dstCol * out, d.y + row * out,
                                   side * (120.0f + 40.0f * row), row == 0 ? -420.0f : -260.0f,
                                   0.0f, side * 420.0f, SHARD_LIFE});
    }
}

void DecorBuilder::update(float dt) {
    for(Shard& s : m_shards){
        s.vy += SHARD_GRAVITY * dt;
        s.x  += s.vx * dt;
        s.y  += s.vy * dt;
        s.angle += s.spin * dt;
        s.life  -= dt;
    }
    m_shards.erase(std::remove_if(m_shards.begin(), m_shards.end(),
                                  [](const Shard& s){ return s.life <= 0.0f; }), m_shards.end());
}

void DecorBuilder::render(SDL_Renderer* renderer) {
    SDL_Texture* sheet = Engine::Get().getAssetManager().getTexture(TextureType::DECOR_SHEET);
    if(!sheet) return;
    SDL_SetTextureScaleMode(sheet, SDL_SCALEMODE_NEAREST);

    const Cull::View view = Cull::world();
    const float camX = view.x, camY = view.y;

    for(const Decor& d : m_decor){
        if(d.broken || !Cull::hit(view, d.x, d.y, DECOR_SIZE, DECOR_SIZE)) continue;
        const SDL_FRect src{d.variant * DECOR_CELL, m_row * DECOR_CELL, DECOR_CELL, DECOR_CELL};
        const SDL_FRect dst{d.x - camX, d.y - camY, DECOR_SIZE, DECOR_SIZE};
        SDL_RenderTextureRotated(renderer, sheet, &src, &dst, 0.0, nullptr,
                                 d.flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    }
    for(const Shard& s : m_shards){
        const SDL_FRect dst{s.x - camX, s.y - camY, DECOR_SIZE * 0.5f, DECOR_SIZE * 0.5f};
        SDL_SetTextureAlphaModFloat(sheet, std::min(1.0f, s.life / (SHARD_LIFE * 0.5f)));
        SDL_RenderTextureRotated(renderer, sheet, &s.src, &dst, s.angle, nullptr, SDL_FLIP_NONE);
    }
    SDL_SetTextureAlphaModFloat(sheet, 1.0f);
}
