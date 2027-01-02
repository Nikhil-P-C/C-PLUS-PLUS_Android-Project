//
// Created by LENOVO on 02-01-2027.
//
// Ankylosaur: its texture stages and how its state is drawn. It has its own BossTextureManager.
#include "level/Bosses.h"
#include "level/AnkylosaurAtlas.hpp"
#include "level/AnkylosaurScenes.hpp"
#include "utils/FrameClock.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <iterator>
#include <string>

namespace {
    enum Clip { GROUND_WAVE, IMPACT, CLODS, CLUB_WAKE, GRASS, INTRO, IDLE, SEEK, ATK0, ATK1, ATK2, HIT, DEATH };
    constexpr float PX = 2.0f;                                   // game px per art px
    constexpr unsigned int FRAME_MS = 20;

    // pages of the named states in the pack's own table, without repeats
    std::vector<int> pagesOf(std::initializer_list<const char*> keys) {
        std::vector<int> out;
        for (const char* key : keys)
            for (const auto& s : AnkylosaurAtlas::states) {
                if (SDL_strcmp(s.key, key) != 0) continue;
                for (int i = 0; i < s.count; ++i)
                    if (std::find(out.begin(), out.end(), s.pages[i]) == out.end()) out.push_back(s.pages[i]);
                break;
            }
        return out;
    }
    void drawFrame(SDL_Renderer* r, BossTextureManager& tex, int clip, int frame, float x, float y,
                   bool mirror, float deg = 0.0f, float alpha = 1.0f, Uint8 other = 255) {
        const AnkylosaurAtlas::Frame* f = AnkylosaurAtlas::at(AnkylosaurAtlas::clips[clip], frame);
        if (!f || f->page < 0 || alpha <= 0.0f) return;
        const AnkylosaurAtlas::Placement p = AnkylosaurAtlas::place(*f, x, y, PX, mirror);
        if (p.x > 1800.0f || p.x + p.w < -200.0f) return;
        SDL_Texture* t = tex.page(r, f->page);
        if (!t) return;
        const SDL_FRect src{(float)f->x, (float)f->y, (float)f->w, (float)f->h}, dst{p.x, p.y, p.w, p.h};
        const SDL_FPoint pivot{p.centerX, p.centerY};
        SDL_SetTextureAlphaModFloat(t, alpha);
        SDL_SetTextureColorMod(t, 255, other, other);
        SDL_RenderTextureRotated(r, t, &src, &dst, mirror ? -deg : deg, &pivot, mirror ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
        SDL_SetTextureColorMod(t, 255, 255, 255);
        SDL_SetTextureAlphaMod(t, 255);
    }
    // one boss frame plus the effects that belong to it
    void drawAction(SDL_Renderer* r, BossTextureManager& tex, int clip, unsigned int ms,
                    const AnkylosaurScenes::Layer* layers, const AnkylosaurScenes::Sample* samples, size_t count,
                    float x, float feet, bool right, Uint8 tint) {
        const size_t i = std::min<size_t>(ms / FRAME_MS, count - 1);
        drawFrame(r, tex, clip, (int)i, x, feet, right, 0.0f, 1.0f, tint);
        for (int n = samples[i].first; n < samples[i].first + samples[i].count; ++n) {
            const AnkylosaurScenes::Layer& l = layers[n];
            drawFrame(r, tex, l.clip, l.frame, x + (right ? -l.dx : l.dx) * PX, feet + l.dy * PX, l.mirror != right, l.deg, l.alpha);
        }
    }
#define ACTION(n) AnkylosaurScenes::n##_layers, AnkylosaurScenes::n##_samples, std::size(AnkylosaurScenes::n##_samples)
}

void BossBuilder::updateAnkylosaurTextures(SDL_Renderer* r, size_t i) {
    const Boss& b = m_bosses[i];
    if (!m_bossTextures[i]) {
        std::vector<std::string> files;
        for (const auto& page : AnkylosaurAtlas::pages) files.emplace_back(page.file);
        m_bossTextures[i] = std::make_shared<BossTextureManager>(std::move(files));
    }
    const auto combat = [] { return pagesOf({"idle", "seek", "hit", "attack0", "attack1", "attack2"}); };
    std::vector<int> now, next;
    if (b.isDead()) now = pagesOf({"death"});
    else if (b.state == BossState::DORMANT) {                    // nothing is loaded until the player gets close
        if (std::fabs((m_playerRect.x + m_playerRect.w * 0.5f) - (b.x + b.w * 0.5f)) < 2000.0f) { now = pagesOf({"intro"}); next = combat(); }
    }
    else if (b.state == BossState::INTRO) { now = pagesOf({"intro"}); next = combat(); }
    else { now = combat(); if (b.maxHp > 0 && b.hp * 100 <= b.maxHp * 35) next = pagesOf({"death"}); }
    m_bossTextures[i]->update(r, now, next);
}

bool BossBuilder::renderAnkylosaur(SDL_Renderer* r, const Boss& b, size_t index, int camX, int camY) const {
    BossTextureManager& tex = *m_bossTextures[index];
    const BossDef* def = getBossDef(b.type);
    const unsigned int now = FrameClock::now();
    const unsigned int t = now > b.stateStart ? now - b.stateStart : 0u;
    const bool right = b.isFacingRight;
    const float x = b.x + b.w * 0.5f - (float)camX, feet = b.y + b.h - (float)camY;
    const Uint8 tint = (b.isHurt || now < b.whiteFlashEnd) ? 140 : 255;

    if (b.isDead()) {
        drawAction(r, tex, DEATH, now > b.deathTime ? now - b.deathTime : 0u, ACTION(death), x, feet, right, 255);
        return true;
    }
    if (b.state == BossState::DORMANT || b.state == BossState::INTRO) {
        drawAction(r, tex, INTRO, b.state == BossState::DORMANT ? 0u : t, ACTION(intro), x, feet, right, 255);
        return true;
    }
    const bool stunned = now < b.staggerUntil;
    if (def && !stunned && b.attack >= 0 && b.attack < 3 &&
        (b.state == BossState::TELEGRAPH || b.state == BossState::ATTACKING || b.state == BossState::RECOVER)) {
        // the art's wind-up / strike / recovery (ms), each stretched onto the game's timer for it
        static const float ART[3][3] = {{800, 450, 1000}, {800, 1000, 1000}, {850, 1000, 1100}};
        const BossAttackDef& a = def->attacks[b.attack];
        float from = 0.0f, span = ART[b.attack][0], total = (float)a.windupMs;
        if (b.state == BossState::ATTACKING) { from = ART[b.attack][0]; span = ART[b.attack][1];
            total = b.attack == 2 ? 1000.0f : (float)a.activeMs; }   // the leap ends on landing
        if (b.state == BossState::RECOVER)   { from = ART[b.attack][0] + ART[b.attack][1]; span = ART[b.attack][2];
            total = (float)(a.recoverMs + b.extraRecoverMs); }
        const float k = total > 0.0f ? std::clamp((float)t / total, 0.0f, 0.999f) : 0.0f;
        const unsigned int ms = (unsigned int)(from + k * span);
        if (b.attack == 0)      drawAction(r, tex, ATK0, ms, ACTION(attack0), x, feet, right, tint);
        else if (b.attack == 1) drawAction(r, tex, ATK1, ms, ACTION(attack1), x, feet, right, tint);
        else                    drawAction(r, tex, ATK2, ms, ACTION(attack2), x, feet, right, tint);
        return true;
    }
    const bool hurt = stunned || b.isHurt;
    const int clip = hurt ? HIT : std::fabs(b.artVx) > 40.0f ? SEEK : IDLE;
    const int count = AnkylosaurAtlas::clips[clip].count;
    const int frame = hurt ? std::min((int)(t / FRAME_MS), count - 1) : (int)((now / FRAME_MS) % (unsigned int)count);
    drawFrame(r, tex, clip, frame, x, feet, right, 0.0f, 1.0f, tint);
    return true;
}

void BossBuilder::renderAnkylosaurWaves(SDL_Renderer* r, int camX, int camY) const {
    for (size_t i = 0; i < m_bosses.size() && i < m_bossTextures.size(); ++i) {
        if (!m_bossTextures[i] || m_bosses[i].type != BossType::PLAINS_ANKYLOSAUR) continue;
        for (const BossHazard& h : m_hazards) {                   // art drawn on the real hitboxes
            if (h.source != BossAttackKind::SHOCKWAVE || h.warn > 0.0f) continue;
            const int count = AnkylosaurAtlas::clips[GROUND_WAVE].count;
            drawFrame(r, *m_bossTextures[i], GROUND_WAVE, (int)((FrameClock::now() / FRAME_MS) % (unsigned int)count),
                      h.x + h.w * 0.5f - camX, h.y + h.h - camY, h.vx > 0.0f);
        }
    }
}
