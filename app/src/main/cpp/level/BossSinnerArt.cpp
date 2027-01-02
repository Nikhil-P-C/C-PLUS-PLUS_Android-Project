//
// Created by LENOVO on 01-01-2027.
//
// Ancient Sinner: which atlas pages each part of the fight needs, and how its state is drawn.
#include "level/Bosses.h"
#include "level/AncientSinnerAtlas.hpp"
#include "level/AncientSinnerScenes.hpp"
#include "utils/Camera.h"
#include "utils/FrameClock.h"
#include <algorithm>
#include <cmath>
#include <iterator>

namespace {
    enum Clip { CROSS, LINKS, DUST, SCREAM, WAVE, STAR, PARRY, EMBERS, WINGS, WING_FRONT, BREATH, BEAM1, BEAM2,
        SLASH0, SLASH1, SLASH2, SLASH3, INTRO, P1_IDLE, P1_SEEK, P1_HIT, P2_IDLE, P2_SEEK, P2_HIT, BERSERK,
        P1_ATK0, P1_ATK2, P1_ATK3, P2_ATK1, P2_ATK2, P2_ATK3, RAGE, DASH, DEATH, WING_IMPACT };
    constexpr float PX = 2.0f;                                  // game px per art px

    template <size_t N> std::vector<int> list(const int (&a)[N]) { return std::vector<int>(a, a + N); }

    unsigned int clipMs(int clip) {
        unsigned int t = 0;
        for (int i = 0; i < AncientSinner::clips[clip].count; ++i) t += AncientSinner::at(AncientSinner::clips[clip], i)->ms;
        return t;
    }
    int frameAt(int clip, unsigned int ms, bool loop) {
        const AncientSinner::Clip& c = AncientSinner::clips[clip];
        const unsigned int total = clipMs(clip);
        if (total == 0) return 0;
        ms = loop ? ms % total : std::min(ms, total - 1);
        for (int i = 0; i < c.count; ++i) {
            const unsigned int d = AncientSinner::at(c, i)->ms;
            if (ms < d) return i;
            ms -= d;
        }
        return c.count - 1;
    }
    void drawFrame(SDL_Renderer* r, BossTextureManager& tex, int clip, int frame, float x, float y,
                   bool mirror, float deg = 0.0f, float alpha = 1.0f, Uint8 red = 255, Uint8 other = 255) {
        const AncientSinner::Frame* f = AncientSinner::at(AncientSinner::clips[clip], frame);
        if (!f || f->page < 0 || alpha <= 0.0f) return;
        const AncientSinner::Placement p = AncientSinner::place(*f, x, y, PX, mirror);
        if (p.x > 1600.0f + 200.0f || p.x + p.w < -200.0f) return;
        SDL_Texture* t = tex.page(r, f->page);
        if (!t) return;
        const SDL_FRect src{(float)f->x, (float)f->y, (float)f->w, (float)f->h};
        const SDL_FRect dst{p.x, p.y, p.w, p.h};
        const SDL_FPoint pivot{p.centerX, p.centerY};
        SDL_SetTextureAlphaModFloat(t, alpha);
        SDL_SetTextureColorMod(t, red, other, other);
        SDL_RenderTextureRotated(r, t, &src, &dst, mirror ? -deg : deg, &pivot,
                                 mirror ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
        SDL_SetTextureColorMod(t, 255, 255, 255);
        SDL_SetTextureAlphaMod(t, 255);
    }
    void drawScene(SDL_Renderer* r, BossTextureManager& tex, const SinnerScenes::Layer* layers,
                   const SinnerScenes::Sample& s, float x, float y, bool mirrorAll, Uint8 red = 255, Uint8 other = 255) {
        for (int i = s.first; i < s.first + s.count; ++i) {
            const SinnerScenes::Layer& l = layers[i];
            drawFrame(r, tex, l.clip, l.frame, x + (mirrorAll ? -l.dx : l.dx) * PX, y + l.dy * PX,
                      l.mirror != mirrorAll, l.deg, l.alpha, red, other);
        }
    }
    struct Attack { int clip; const SinnerScenes::Layer* layers; const SinnerScenes::Sample* samples; const int* phase; };
#define ATK(n, id) Attack{id, SinnerScenes::n##_layers, SinnerScenes::n##_samples, SinnerScenes::n##_phases}
    Attack attackArt(int slot, bool p2) {
        if (slot == 0) return ATK(p1_attack0, P1_ATK0);
        if (slot == 1) return ATK(p2_attack1, P2_ATK1);
        if (slot == 2) return p2 ? ATK(p2_attack2, P2_ATK2) : ATK(p1_attack2, P1_ATK2);
        return p2 ? ATK(p2_attack3, P2_ATK3) : ATK(p1_attack3, P1_ATK3);
    }
#undef ATK
}

void BossBuilder::updateBossTextures(SDL_Renderer* r) {
    m_bossTextures.resize(m_bosses.size());
    for (size_t i = 0; i < m_bosses.size(); ++i) {
        const Boss& b = m_bosses[i];
        if (b.type == BossType::SHAFT_BRONTOS) { updateBrontosTextures(r, i); continue; }
        if (b.type == BossType::PLAINS_ANKYLOSAUR) { updateAnkylosaurTextures(r, i); continue; }
        if (b.type != BossType::STONE_ANCIENT_SINNER) continue;        // other bosses have no atlas art yet
        if (!m_bossTextures[i]) {
            std::vector<std::string> files;
            for (const auto& page : AncientSinner::pages) files.emplace_back(page.file);
            m_bossTextures[i] = std::make_shared<BossTextureManager>(std::move(files));
        }
        using namespace AncientSinner;
        const bool p2 = b.phase != BossPhase::PHASE_1;
        const float hp = b.maxHp > 0 ? (float)b.hp / (float)b.maxHp : 1.0f;
        std::vector<int> now, next;
        if (b.isDead())                               now = list(deathPages);
        else if (b.state == BossState::DORMANT) {     // nothing is loaded until the player gets close
            if (std::fabs((m_playerRect.x + m_playerRect.w * 0.5f) - (b.x + b.w * 0.5f)) < 2000.0f) { now = list(introPages); next = list(phase1Pages); }
        }
        else if (b.state == BossState::INTRO)         { now = list(introPages); next = list(phase1Pages); }
        else if (b.state == BossState::PHASE_TRANSITION) { now = list(transitionPages); next = list(phase2Pages); }
        else if (b.state == BossState::QTE)           { now = list(qtePages); next = list(deathPages); }
        else if (!p2)                                 { now = list(phase1Pages); if (hp <= 0.65f) next = list(transitionPages); }
        else                                          { now = list(phase2Pages); if (hp <= 0.20f) next = list(qtePages); }
        m_bossTextures[i]->update(r, now, next);
    }
}

bool BossBuilder::renderSinner(SDL_Renderer* r, const Boss& b, size_t index, int camX, int camY) const {
    if (index >= m_bossTextures.size() || !m_bossTextures[index]) return false;
    if (b.type == BossType::SHAFT_BRONTOS) return renderBrontos(r, b, index, camX, camY);
    if (b.type == BossType::PLAINS_ANKYLOSAUR) return renderAnkylosaur(r, b, index, camX, camY);
    if (b.type != BossType::STONE_ANCIENT_SINNER) return false;
    BossTextureManager& tex = *m_bossTextures[index];
    const BossDef* def = getBossDef(b.type);
    const unsigned int now = FrameClock::now();
    const unsigned int t = now > b.stateStart ? now - b.stateStart : 0u;
    const bool p2 = b.phase != BossPhase::PHASE_1;
    const bool right = b.isFacingRight;
    const float x = b.x + b.w * 0.5f - (float)camX;
    const float feet = b.y + b.h - (float)camY;
    const Uint8 tint = (b.isHurt || now < b.whiteFlashEnd) ? 140 : 255;

    if (b.isDead()) {                                            // falls to the floor from wherever the last dash ended
        const unsigned int dt = now > b.deathTime ? now - b.deathTime : 0u;
        const size_t n = std::size(SinnerScenes::death_samples);
        const size_t s = std::min<size_t>(dt / 20u, n - 1);
        drawScene(r, tex, SinnerScenes::death_layers, SinnerScenes::death_samples[s], x, m_floorY - (float)camY, right);
        return true;
    }
    if (b.state == BossState::DORMANT || b.state == BossState::INTRO) {
        const size_t n = std::size(SinnerScenes::intro_samples);
        const size_t s = b.state == BossState::DORMANT ? 0 : std::min<size_t>(t / 20u, n - 1);
        drawScene(r, tex, SinnerScenes::intro_layers, SinnerScenes::intro_samples[s], x, feet, right);
        return true;
    }
    if (b.state == BossState::PHASE_TRANSITION) { drawFrame(r, tex, BERSERK, frameAt(BERSERK, t, false), x, feet, right); return true; }
    if (b.state == BossState::QTE) {
        const bool rage = now < b.qteRageUntil;
        const int clip = rage ? RAGE : DASH;
        drawFrame(r, tex, clip, frameAt(clip, t, !rage), x, feet, right, 0.0f, 1.0f, 255, tint);
        return true;
    }
    const bool stunned = now < b.staggerUntil;
    const bool attacking = def && b.attack >= 0 && b.attack < def->attackCount && !stunned &&
                           (b.state == BossState::TELEGRAPH || b.state == BossState::ATTACKING || b.state == BossState::RECOVER);
    if (attacking) {
        // the art has its own wind-up / strike / recovery; each is stretched onto the game's timer for it
        const BossAttackDef& a = def->attacks[b.attack];
        const Attack art = attackArt(b.attack, p2);
        float from = 0.0f, span = (float)art.phase[0], total = a.windupMs * (p2 ? BOSS_PHASE2_WINDUP_MUL : 1.0f);
        if (b.state == BossState::ATTACKING) { from = (float)art.phase[0]; span = (float)art.phase[1]; total = (float)a.activeMs; }
        if (b.state == BossState::RECOVER)   { from = (float)(art.phase[0] + art.phase[1]); span = (float)art.phase[2];
            total = a.recoverMs * (p2 ? BOSS_PHASE2_RECOVER_MUL : 1.0f) + b.extraRecoverMs; }
        const float k = total > 0.0f ? std::clamp((float)t / total, 0.0f, 0.999f) : 0.0f;
        const int f = frameAt(art.clip, (unsigned int)(from + k * span), false);
        drawFrame(r, tex, art.clip, f, x, feet, right, 0.0f, 1.0f, 255, tint);
        drawScene(r, tex, art.layers, art.samples[f], x, feet, right);
        return true;
    }
    const int hit = p2 ? P2_HIT : P1_HIT;
    const bool moving = std::fabs(b.artVx) > 40.0f;
    const int clip = (stunned || b.isHurt) ? hit : moving ? (p2 ? P2_SEEK : P1_SEEK) : (p2 ? P2_IDLE : P1_IDLE);
    drawFrame(r, tex, clip, frameAt(clip, clip == hit ? t : now, clip != hit), x, feet, right, 0.0f, 1.0f, 255, tint);
    return true;
}

void BossBuilder::renderSinnerBeam(SDL_Renderer* r, int camX, int camY) const {
    for (size_t i = 0; i < m_bosses.size() && i < m_bossTextures.size(); ++i) {
        const Boss& b = m_bosses[i];
        if (!m_bossTextures[i] || b.isDead() || b.state != BossState::ATTACKING || b.attack != 3) continue;
        const float dx = b.beamX2 - b.beamX1, dy = b.beamY2 - b.beamY1;
        const float len = std::sqrt(dx * dx + dy * dy);
        const int clip = b.phase == BossPhase::PHASE_1 ? BEAM1 : BEAM2;
        const AncientSinner::Frame* f = AncientSinner::at(AncientSinner::clips[clip], frameAt(clip, FrameClock::now(), true));
        if (len < 1.0f || !f || f->page < 0) continue;
        SDL_Texture* t = m_bossTextures[i]->page(r, f->page);
        if (!t) continue;
        const SDL_FRect src{(float)f->x, (float)f->y, (float)f->w, (float)f->h};
        const SDL_FRect dst{b.beamX1 - camX, b.beamY1 - camY - f->pivotY * PX, len, f->h * PX};
        const SDL_FPoint pivot{0.0f, f->pivotY * PX};
        SDL_RenderTextureRotated(r, t, &src, &dst, std::atan2(dy, dx) * 180.0 / 3.14159265358979, &pivot, SDL_FLIP_NONE);
    }
}
