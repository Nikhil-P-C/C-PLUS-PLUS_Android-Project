//
// Created by LENOVO on 03-08-2026.
//
#include "HUDOverlayState.h"
#include <cmath>
#include <algorithm>

namespace {
    // soft filled circle as a triangle fan (additive glow rings are stacked from these)
    void fillDisc(SDL_Renderer* r, float cx, float cy, float rad, SDL_FColor c){
        constexpr int N = 28;
        SDL_Vertex v[N + 1];
        int idx[N * 3];
        v[0] = {{cx, cy}, c, {0.0f, 0.0f}};
        for(int i = 0; i < N; ++i){
            const float a = (float)i * (6.2831853f / (float)N);
            v[i + 1] = {{cx + std::cos(a) * rad, cy + std::sin(a) * rad}, c, {0.0f, 0.0f}};
            idx[i * 3] = 0; idx[i * 3 + 1] = i + 1; idx[i * 3 + 2] = (i + 1) % N + 1;
        }
        SDL_RenderGeometry(r, nullptr, v, N + 1, idx, N * 3);
    }
    // which heart is the "last stand heart": the final one still alive
    int lastStandHeart(int hp, int count){ return std::clamp(hp, 1, std::max(1, count)) - 1; }
}
void HUDOverlayState::render(SDL_Renderer *renderer) {
    m_renderer =renderer;
    renderLastStandAura(renderer);                       // behind the hearts
    for(size_t i = 0; i < m_hearts.size(); i++){
        SDL_FRect dst = m_hearts[i].heartRect;
        SDL_FRect src{0.00f + (float)m_hearts[i].currentFrame * m_spriteWidth,0.0f,
                      (float)m_spriteWidth,(float)m_spriteHeight};
        SDL_RenderTexture(renderer,Engine::Get().getAssetManager().getTexture(TextureType::HUD_HEALTH_HEART),
                          &src,&dst);
    }
    renderShatter(renderer);                             // in front of the hearts
    renderMagicBar(renderer);
    renderFruitCounter(renderer);

    // Pisuke's gift: a small diamond under the magic bar. Gold = the last stand is ready this level, grey = already used.
    const PlayerDetail& pd = PlayerDetail::getInstance();
    if(pd.hasLastStand()){
        const bool ready = pd.isLastStandReady();
        const float pulse = ready ? 0.75f + 0.25f * std::sin((float)SDL_GetTicks() * 0.005f) : 0.5f;
        const SDL_FColor c = ready ? SDL_FColor{1.0f, 0.82f, 0.30f, pulse} : SDL_FColor{0.55f, 0.55f, 0.60f, 0.6f};
        const float cx = 42.0f, cy = 116.0f, r = 11.0f;
        const SDL_Vertex v[4] = {{{cx, cy - r}, c, {0, 0}}, {{cx + r, cy}, c, {0, 0}}, {{cx, cy + r}, c, {0, 0}}, {{cx - r, cy}, c, {0, 0}}};
        const int idx[6] = {0, 1, 2, 0, 2, 3};
        SDL_BlendMode prevBlend = SDL_BLENDMODE_NONE;
        SDL_GetRenderDrawBlendMode(renderer, &prevBlend);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_RenderGeometry(renderer, nullptr, v, 4, idx, 6);
        SDL_SetRenderDrawBlendMode(renderer, prevBlend);
    }
}

void HUDOverlayState::renderLastStandAura(SDL_Renderer* renderer) const {
    const PlayerDetail& pd = PlayerDetail::getInstance();
    if(!pd.hasLastStand() || !pd.isLastStandReady() || m_hearts.empty() || pd.getPlayerHP() <= 0) return;
    const int i = lastStandHeart(pd.getPlayerHP(), (int)m_hearts.size());
    const SDL_FRect& hr = m_hearts[i].heartRect;
    const float cx = hr.x + hr.w * 0.5f, cy = hr.y + hr.h * 0.5f;
    const float t = (float)SDL_GetTicks() * 0.001f;
    const float pulse = 0.5f + 0.5f * std::sin(t * 3.2f);
    const float boost = (pd.getPlayerHP() == 1) ? 1.5f : 1.0f;      // on the very last heart the aura burns brighter

    SDL_BlendMode prev = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(renderer, &prev);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_ADD);
    const float base = 34.0f + 4.0f * pulse;
    for(int k = 0; k < 7; ++k){                                      // stacked discs = a soft golden halo
        const float rad = base * (1.0f - 0.13f * (float)k) + 14.0f;
        fillDisc(renderer, cx, cy, rad, SDL_FColor{1.0f, 0.78f, 0.28f, (0.05f + 0.012f * (float)k) * boost});
    }
    for(int k = 0; k < 6; ++k){                                      // tiny sparks orbiting the heart
        const float ang = t * 1.6f + (float)k * 1.0471976f;
        const float orad = 38.0f + 3.0f * std::sin(t * 2.0f + (float)k);
        fillDisc(renderer, cx + std::cos(ang) * orad, cy + std::sin(ang) * orad * 0.8f, 2.6f, SDL_FColor{1.0f, 0.92f, 0.62f, 0.85f});
    }
    SDL_SetRenderDrawBlendMode(renderer, prev);
}

void HUDOverlayState::spawnShatter(float cx, float cy){
    m_ringAge = 0.0f; m_ringX = cx; m_ringY = cy;
    for(int i = 0; i < 22 && m_shards.size() < 60; ++i){
        const float ang = (float)i * (6.2831853f / 22.0f) + (float)(i % 3) * 0.17f;
        const float sp = 90.0f + (float)((i * 37) % 160);
        GoldShard g;
        g.x = cx; g.y = cy;
        g.vx = std::cos(ang) * sp;
        g.vy = std::sin(ang) * sp - 90.0f;
        g.rot = (float)i; g.spin = ((i % 2) ? 1.0f : -1.0f) * (4.0f + (float)(i % 5));
        g.size = 5.0f + (float)((i * 13) % 9);
        g.age = 0.0f; g.life = 0.7f + (float)((i * 11) % 6) * 0.1f;
        m_shards.push_back(g);
    }
}

void HUDOverlayState::renderShatter(SDL_Renderer* renderer) const {
    if(m_shards.empty() && m_ringAge < 0.0f) return;
    SDL_BlendMode prev = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(renderer, &prev);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_ADD);
    if(m_ringAge >= 0.0f){                                           // a golden flash that blows outward
        const float k = std::min(1.0f, m_ringAge / 0.45f);
        const float rad = 20.0f + 70.0f * k;
        const float a = (1.0f - k) * (1.0f - k);
        fillDisc(renderer, m_ringX, m_ringY, rad, SDL_FColor{1.0f, 0.84f, 0.38f, 0.30f * a});
        fillDisc(renderer, m_ringX, m_ringY, rad * 0.55f, SDL_FColor{1.0f, 0.95f, 0.75f, 0.35f * a});
    }
    for(const GoldShard& g : m_shards){                              // each shard is a spinning golden triangle
        const float k = g.age / g.life;
        const float a = (1.0f - k);
        const float s = g.size * (1.0f - 0.4f * k);
        SDL_Vertex v[3];
        for(int j = 0; j < 3; ++j){
            const float ang = g.rot + (float)j * 2.0943951f + (j == 1 ? 0.5f : 0.0f);
            const float rr = (j == 0) ? s : s * 0.6f;
            v[j] = {{g.x + std::cos(ang) * rr, g.y + std::sin(ang) * rr},
                    SDL_FColor{1.0f, j == 0 ? 0.95f : 0.76f, j == 0 ? 0.62f : 0.26f, a}, {0.0f, 0.0f}};
        }
        SDL_RenderGeometry(renderer, nullptr, v, 3, nullptr, 0);
    }
    SDL_SetRenderDrawBlendMode(renderer, prev);
}

void HUDOverlayState::renderMagicBar(SDL_Renderer* renderer) const {
    const PlayerDetail& pd = PlayerDetail::getInstance();
    const float frac = std::clamp(m_shownMagic / pd.getMaxMagic(), 0.0f, 1.0f);
    const SDL_FRect box{30.0f, 82.0f, 300.0f, 14.0f};
    SDL_BlendMode prev = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(renderer, &prev);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 10, 8, 24, 170);
    SDL_RenderFillRect(renderer, &box);
    const SDL_FRect fill{box.x + 2.0f, box.y + 2.0f, (box.w - 4.0f) * frac, box.h - 4.0f};
    SDL_SetRenderDrawColor(renderer, 120, 110, 255, 235);
    SDL_RenderFillRect(renderer, &fill);
    const SDL_FRect shine{fill.x, fill.y, fill.w, (box.h - 4.0f) * 0.4f};
    SDL_SetRenderDrawColor(renderer, 190, 185, 255, 120);
    SDL_RenderFillRect(renderer, &shine);
    SDL_SetRenderDrawColor(renderer, 190, 185, 255, 220);
    SDL_RenderRect(renderer, &box);
    SDL_SetRenderDrawBlendMode(renderer, prev);
}

void HUDOverlayState::renderFruitCounter(SDL_Renderer* renderer) const {
    SDL_Texture* apple = Engine::Get().getAssetManager().getTexture(TextureType::FRUIT_APPLE);
    if(apple){
        const int frame = (int)(SDL_GetTicks() / 55) % 17;                    // the same spin the pickup has
        const SDL_FRect src{(float)frame * 32.0f, 0.0f, 32.0f, 32.0f};
        const SDL_FRect dst{28.0f, 104.0f, 40.0f, 40.0f};
        SDL_RenderTexture(renderer, apple, &src, &dst);
    }
    if(m_fruitText){
        const SDL_FRect dst{76.0f, 108.0f + (40.0f - m_fruitTextH) * 0.5f - 4.0f, m_fruitTextW, m_fruitTextH};
        SDL_RenderTexture(renderer, m_fruitText, nullptr, &dst);
    }
}

void HUDOverlayState::refreshFruitText(){
    const int fruit = PlayerDetail::getInstance().getFruit();
    if(fruit == m_shownFruit || !m_font) return;
    m_shownFruit = fruit;
    if(m_fruitText){ SDL_DestroyTexture(m_fruitText); m_fruitText = nullptr; }
    const std::string text = "x " + std::to_string(fruit);
    if(SDL_Surface* s = TTF_RenderText_Solid(m_font, text.c_str(), 0, SDL_Color{255, 255, 255, 255})){
        m_fruitText = SDL_CreateTextureFromSurface(m_renderer, s);
        m_fruitTextW = (float)s->w; m_fruitTextH = (float)s->h;
        SDL_DestroySurface(s);
    }
}

// hearts follow the max HP: 5 at the start, up to 8 with the shop's heart upgrades
void HUDOverlayState::ensureHearts(){
    const int wanted = PlayerDetail::getInstance().getMaxHP();
    while((int)m_hearts.size() < wanted){
        const float x = 25.0f + 70.0f * (float)m_hearts.size();
        m_hearts.emplace_back(SDL_FRect{x, 0.0f, 75.0f, 75.0f});
    }
}

void HUDOverlayState::update(float dt) {
    ensureHearts();
    refreshFruitText();
    {   // ease the bar towards the real magic value
        const float target = PlayerDetail::getInstance().getMagic();
        m_shownMagic += (target - m_shownMagic) * std::min(1.0f, dt * 10.0f);
        if(std::fabs(target - m_shownMagic) < 0.2f) m_shownMagic = target;
    }
    updateAnimation();

    // the golden last-stand aura was just spent: shatter it where the last stand heart sits
    if(PlayerDetail::getInstance().takeLastStandBroke() && !m_hearts.empty()){
        const int hi = lastStandHeart(PlayerDetail::getInstance().getPlayerHP(), (int)m_hearts.size());
        const SDL_FRect& hr = m_hearts[hi].heartRect;
        spawnShatter(hr.x + hr.w * 0.5f, hr.y + hr.h * 0.5f);
    }
    for(size_t i = 0; i < m_shards.size();){
        GoldShard& g = m_shards[i];
        g.age += dt;
        if(g.age >= g.life){ g = m_shards.back(); m_shards.pop_back(); continue; }
        g.vy += 900.0f * dt;
        g.x += g.vx * dt; g.y += g.vy * dt;
        g.rot += g.spin * dt;
        ++i;
    }
    if(m_ringAge >= 0.0f){ m_ringAge += dt; if(m_ringAge > 0.5f) m_ringAge = -1.0f; }

    int currentHP = PlayerDetail::getInstance().getPlayerHP();
    if (currentHP < 0) currentHP = 0;
    if (currentHP > (int)m_hearts.size()) currentHP = (int)m_hearts.size();

    if (m_prevHealth > currentHP) {
        // lost one or more hearts - kick off the hurt animation on each newly-lost heart
        for (int i = currentHP; i < m_prevHealth; i++) {
            m_hearts[i].heartAniType = HeartAniType::HURT;
        }
    } else if (m_prevHealth < currentHP) {
        // gained one or more hearts (heal/respawn) - bring the newly-restored ones
        // straight back to IDLE. Previously this used the stale m_lastHeart index and
        // re-idled a heart that was already alive, leaving the actually-restored heart
        // stuck on its LOST frame - which is why the HUD could drift out of sync with HP.
        for (int i = m_prevHealth; i < currentHP; i++) {
            m_hearts[i].heartAniType = HeartAniType::IDLE;
            m_hearts[i].currentFrame = m_hearts[i].animation.startIndex;
        }
    }

    m_prevHealth = currentHP;
    m_lastHeart = currentHP;
}

bool HUDOverlayState::handleEvents(SDL_Event &event) {

    return false;
}
void HUDOverlayState::updateAnimation() {
    for (auto& heart : m_hearts)
    {
        switch (heart.heartAniType) {
            case HeartAniType::IDLE:
                heart.animation.startIndex = 0;
                heart.animation.lastIndex = 3;
                break;
            case HeartAniType::HURT:
                heart.animation.startIndex = 4;
                heart.animation.lastIndex = 7;
                break;
            case HeartAniType::LOST:
                heart.animation.startIndex = 8;
                heart.animation.lastIndex = 8;
                break;

        }
    }
    unsigned int m_aniNowTime = SDL_GetTicks();
    for(auto& heart:m_hearts)
    {
        if((heart.currentFrame == heart.animation.lastIndex)&& heart.heartAniType == HeartAniType::HURT)
            heart.heartAniType =HeartAniType::LOST;
        if (m_aniNowTime - heart.aniLastTime > m_aniFrameDelay) {
            if (heart.currentFrame < heart.animation.startIndex)
                heart.currentFrame = heart.animation.startIndex;
            if (heart.currentFrame < heart.animation.lastIndex)
                heart.currentFrame++;
            else
                heart.currentFrame =heart.animation.startIndex;
            heart.aniLastTime = m_aniNowTime;
        }

    }
}

HUDOverlayState::HUDOverlayState(SDL_Renderer *renderer) {
    this->Name = "HUDState";

    m_renderer =renderer;
    m_hearts.reserve(Upgrades::BASE_HEARTS + Upgrades::MAX_LEVEL[Upgrades::HEART]);
    ensureHearts();

    m_lastHeart=PlayerDetail::getInstance().getPlayerHP();
    m_prevHealth=m_lastHeart;
    for (int i = 0; i < (int)m_hearts.size(); ++i) {
        if(i >= m_lastHeart)
            m_hearts[i].heartAniType = HeartAniType::LOST;
    }
    m_shownMagic = PlayerDetail::getInstance().getMagic();
    m_fontFile = SDL_IOFromFile("Fonts/Pixel Game.otf", "rb");
    if(m_fontFile) m_font = TTF_OpenFontIO(m_fontFile, false, 30);
    refreshFruitText();
    LOGI("HUD overlay state constructor:%p",this);

}
HUDOverlayState::~HUDOverlayState() {
    if(m_fruitText) SDL_DestroyTexture(m_fruitText);
    if(m_font) TTF_CloseFont(m_font);
    if(m_fontFile) SDL_CloseIO(m_fontFile);
    LOGI("HUD overlay state destructor:%p",this);
}