//
// Created by LENOVO on 02-01-2027.
//
// Brontos: a pit, three necks and three heads. The heads follow the game's parts; the necks are generated
// procedurally from their fixed roots to wherever the heads are. It has its own BossTextureManager.
#include "level/Bosses.h"
#include "level/BrontosAtlas.hpp"
#include "level/BrontosNeck.h"
#include "level/BrontosScenes.hpp"
#include "utils/FrameClock.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <string>
#include <initializer_list>

namespace {
    constexpr float PX = 2.0f;

    int findClip(const char* key) {
        for (size_t i = 0; i < std::size(BrontosAtlas::clips); ++i)
            if (SDL_strcmp(BrontosAtlas::clips[i].key, key) == 0) return (int)i;
        return -1;
    }
    // "h1_slam", or "h1_slam_p2" in phase 2 when the pack has one
    int headClip(int head, const char* action, bool p2) {
        char key[32];
        if (p2) { std::snprintf(key, sizeof key, "h%d_%s_p2", head, action); const int c = findClip(key); if (c >= 0) return c; }
        std::snprintf(key, sizeof key, "h%d_%s", head, action);
        return findClip(key);
    }

    void addPages(std::vector<int>& out, int clip) {
        if (clip < 0) return;
        const BrontosAtlas::Clip& c = BrontosAtlas::clips[clip];
        for (int i = 0; i < c.count; ++i) {
            const int p = BrontosAtlas::at(c, i)->page;
            if (p >= 0 && std::find(out.begin(), out.end(), p) == out.end()) out.push_back(p);
        }
    }
    const BrontosAtlas::Frame* frameOf(int clip, int frame, bool loop) {
        if (clip < 0) return nullptr;
        const BrontosAtlas::Clip& c = BrontosAtlas::clips[clip];
        const int i = loop ? frame % c.count : std::clamp(frame, 0, c.count - 1);
        const BrontosAtlas::Frame* f = BrontosAtlas::at(c, i);
        return (f && f->page >= 0) ? f : nullptr;
    }
    void draw(SDL_Renderer* r, BossTextureManager& tex, int clip, int frame, float x, float y, bool mirror,
              bool loop = false, Uint8 other = 255) {
        const BrontosAtlas::Frame* f = frameOf(clip, frame, loop);
        if (!f) return;
        const BrontosAtlas::Placement p = BrontosAtlas::place(*f, x, y, PX, mirror);
        SDL_Texture* t = tex.page(r, f->page);
        if (!t) return;
        const SDL_FRect src{(float)f->x, (float)f->y, (float)f->w, (float)f->h}, dst{p.x, p.y, p.w, p.h};
        SDL_SetTextureColorMod(t, 255, other, other);
        SDL_RenderTextureRotated(r, t, &src, &dst, 0.0, nullptr, mirror ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
        SDL_SetTextureColorMod(t, 255, 255, 255);
    }
    // The neck is painted from its pit root to the head's joint (BrontosNeck, ported from the art script)
    // into a small canvas at art resolution, then shown at the same pixel size as the heads.
    void drawNeck(SDL_Renderer* r, BossTextureManager& tex, int head, SDL_FPoint base, SDL_FPoint joint,
                  float floorY, float ms, float low, float slump, BrontosNeck::Image& image) {
        const float pit = BrontosNeck::pitX(head);
        BrontosNeck::paint(head, pit + (joint.x - base.x) / PX, BrontosNeck::FLOOR + (joint.y - floorY) / PX,
                           ms, low, slump, image);
        SDL_Texture* t = tex.canvas(r, head, 1024, 512);
        if (!t) return;
        const SDL_Rect area{0, 0, image.w, image.h};
        SDL_UpdateTexture(t, &area, image.pixels.data(), image.w * (int)sizeof(uint32_t));
        const SDL_FRect src{0.0f, 0.0f, (float)image.w, (float)image.h};
        const SDL_FRect dst{std::round(base.x + (image.x - pit) * PX), std::round(floorY + (image.y - BrontosNeck::FLOOR) * PX),
                            image.w * PX, image.h * PX};
        SDL_RenderTexture(r, t, &src, &dst);
    }

    const BrontosScenes::Action* findAction(int head, const char* action, bool p2) {
        char name[32];
        for (int pass = p2 ? 0 : 1; pass < 3; ++pass) {          // wanted phase first, then whatever exists
            std::snprintf(name, sizeof name, pass == 1 ? "h%d_%s" : "h%d_%s_p2", head, action);
            for (const auto& a : BrontosScenes::actions) if (SDL_strcmp(a.name, name) == 0) return &a;
        }
        return nullptr;
    }
    int keyIndex(const BrontosScenes::Action& a, unsigned int ms, bool loop) {
        if (loop && a.duration > 0) ms %= (unsigned int)a.duration;
        int i = 0;
        while (i + 1 < a.count && (unsigned int)a.keys[i + 1].t <= ms) ++i;
        return i;
    }

    // what a head is doing, and how far into that animation it is
    struct Pose { const char* action; unsigned int ms; };
    Pose poseOf(const BossPart& p, unsigned int now) {
        const unsigned int el = now > p.t0 ? now - p.t0 : 0u;
        const unsigned int flashLeft = p.hurtFlashEnd > now ? p.hurtFlashEnd - now : 0u;
        if (p.state == 5) return {"dead", now > p.hurtFlashEnd ? now - p.hurtFlashEnd : 0u};
        if (p.state == 0) return flashLeft ? Pose{"hurt", 0u} : Pose{"idle", now};
        if (p.kind == 0) {                                   // slam: warning 950, strike 210, stuck 1700
            const unsigned int from = p.state == 1 ? 0u : p.state == 2 ? 950u : p.state == 3 ? 1160u : 2860u;
            return {"slam", from + el};
        }
        if (p.kind == 1) {                                   // sweep: warning 850, sweep 1534, exposed 700
            const unsigned int from = p.state == 1 ? 0u : p.state == 2 ? 850u : p.state == 3 ? 2384u : 3084u;
            return {"sweep", from + el};
        }
        if (p.state <= 2) return {"grab", (p.state == 1 ? 0u : 700u) + el};
        return {"miss", (p.state == 3 ? 1110u : 2010u) + el};    // the bite found nothing
    }
}

void BossBuilder::updateBrontosTextures(SDL_Renderer* r, size_t i) {
    const Boss& b = m_bosses[i];
    if (!m_bossTextures[i]) {
        std::vector<std::string> files;
        for (const auto& page : BrontosAtlas::pages) files.emplace_back(page.file);
        m_bossTextures[i] = std::make_shared<BossTextureManager>(std::move(files));
    }
    const bool p2 = b.phase != BossPhase::PHASE_1;
    const unsigned int now = FrameClock::now();
    const bool near = std::fabs((m_playerRect.x + m_playerRect.w * 0.5f) - (b.x + b.w * 0.5f)) < 2000.0f;
    std::vector<int> cur, next;
    auto all = [&](std::vector<int>& out, const char* action, bool hot) {
        for (int h = 0; h < 3; ++h) { addPages(out, headClip(h, action, hot)); }
    };
    if (b.isDead()) all(cur, "dead", p2);
    else if (b.state == BossState::DORMANT) { if (near) { all(cur, "intro", false); all(next, "idle", false); } }
    else if (b.state == BossState::INTRO) { all(cur, "intro", false); all(next, "idle", false); }
    else if (b.state == BossState::PHASE_TRANSITION) { all(cur, "phase", false); all(next, "idle", true); }
    else {
        for (const char* fx : {"pit", "mark", "impact", "wave", "grit", "sparks"}) addPages(cur, findClip(fx));
        for (size_t h = 0; h < b.parts.size() && h < 3; ++h) {
            const Pose pose = poseOf(b.parts[h], now);
            addPages(cur, headClip((int)h, "idle", p2));
            addPages(cur, headClip((int)h, pose.action, p2));
        }
        // upcoming: the hurt reaction, and whatever comes with the next change of state
        for (int h = 0; h < 3; ++h) addPages(next, headClip(h, "hurt", p2));
        if (!p2 && b.maxHp > 0 && b.hp * 100 <= b.maxHp * 65) all(next, "phase", false);
        int alive = 0, hpLeft = 0;
        for (const auto& part : b.parts) if (part.state != 5) { ++alive; hpLeft += part.hp; }
        if (alive == 1 && b.maxHp > 0 && hpLeft * 10 <= b.maxHp) all(next, "dead", p2);
    }
    m_bossTextures[i]->update(r, cur, next);
}

bool BossBuilder::renderBrontos(SDL_Renderer* r, const Boss& b, size_t index, int camX, int camY) const {
    if (b.parts.size() < 3) return true;
    BossTextureManager& tex = *m_bossTextures[index];
    const unsigned int now = FrameClock::now();
    const unsigned int t = now > b.stateStart ? now - b.stateStart : 0u;
    const bool p2 = b.phase != BossPhase::PHASE_1;
    const float floor = m_floorY - (float)camY;
    const float playerX = m_playerRect.x + m_playerRect.w * 0.5f;
    if (b.state == BossState::DORMANT && std::fabs(playerX - (b.x + b.w * 0.5f)) >= 2000.0f) return true;

    struct Head { int clip, frame; SDL_FPoint at; bool mirror, loop; };
    Head heads[3];
    static BrontosNeck::Image neckImage;                      // reused, so no allocation every frame
    // 1) necks, 2) pits over their roots, 3) heads: the preview's order
    for (int h = 0; h < 3; ++h) {
        const BossPart& p = b.parts[(size_t)h];
        Pose pose = poseOf(p, now);
        if (b.state == BossState::DORMANT)               pose = {"intro", 0u};
        else if (b.state == BossState::INTRO)            pose = {"intro", t};
        else if (b.state == BossState::PHASE_TRANSITION) pose = {"phase", t};
        else if (b.isDead())                             pose = {"dead", now > b.deathTime ? now - b.deathTime : 0u};
        // scripted moments play exactly as drawn; in the fight the head is wherever the game has it
        const bool scripted = b.state == BossState::DORMANT || b.state == BossState::INTRO ||
                              b.state == BossState::PHASE_TRANSITION || b.isDead();

        const BrontosScenes::Action* action = findAction(h, pose.action, p2);
        if (!action) { pose = {"idle", now}; action = findAction(h, "idle", p2); }
        if (!action) return false;
        const bool idle = SDL_strcmp(pose.action, "idle") == 0;
        const int frame = keyIndex(*action, pose.ms, idle);
        const BrontosScenes::Key& key = action->keys[frame];

        const SDL_FPoint base{p.anchorX - camX, floor};
        const SDL_FPoint game{p.rect.x + p.rect.w * 0.5f - camX, p.rect.y + p.rect.h * 0.5f - camY};
        const bool mirror = scripted ? !key.right : playerX < p.rect.x + p.rect.w * 0.5f;     // sheets face right
        const float side = mirror == !key.right ? 1.0f : -1.0f;                               // turned round since drawn?
        const SDL_FPoint at = scripted ? SDL_FPoint{base.x + key.hx * PX, base.y + key.hy * PX}
                                       : SDL_FPoint{game.x + key.ox * PX * side, game.y + key.oy * PX};

        // the neck ends at the head's joint, wherever the game has the head
        const SDL_FPoint joint{at.x + (key.px - key.hx) * PX * side, at.y + (key.py - key.hy) * PX};
        const bool gone = b.isDead() || p.state == 5;
        const float headY = BrontosNeck::FLOOR + (at.y - floor) / PX;              // height in the art's scene
        const float low = std::clamp((headY - 255.0f) / 36.0f, 0.0f, 1.0f);
        const float fall = std::clamp((float)pose.ms / 350.0f, 0.0f, 1.0f);
        const float slump = gone ? fall * fall * (3.0f - 2.0f * fall) : 0.0f;
        const float clock = idle ? (float)(now % 448800u) : (float)pose.ms;      // 448800 = 100 sway periods
        drawNeck(r, tex, h, base, joint, floor, clock, low * low * (3.0f - 2.0f * low), slump, neckImage);
        heads[h] = {headClip(h, pose.action, p2), frame, at, mirror, idle};
        if (heads[h].clip < 0) heads[h].clip = headClip(h, "idle", p2);
    }

    for (const BossPart& p : b.parts) draw(r, tex, findClip("pit"), 0, p.anchorX - camX, floor, false);

    for (int h = 0; h < 3; ++h) {
        const BossPart& p = b.parts[(size_t)h];
        const Head& head = heads[h];
        const bool dead = b.isDead() || p.state == 5;
        draw(r, tex, head.clip, head.frame, head.at.x, head.at.y, head.mirror, head.loop,
             now < p.hurtFlashEnd && !dead ? 140 : 255);
        if (b.state == BossState::INTRO || b.state == BossState::DORMANT) continue;
        if (p.state == 1 && p.kind == 0) draw(r, tex, findClip("mark"), (int)(now / 40u), p.tx + p.rect.w * 0.5f - camX, floor, false, true);
        if (p.state == 3 && p.kind == 0 && now - p.t0 < 540u) draw(r, tex, findClip("impact"), (int)((now - p.t0) / 20u), head.at.x, floor, false);
        if (p.state == 2 && p.kind == 1) draw(r, tex, findClip("grit"), (int)(now / 20u), head.at.x, floor, false, true);
        if (now < p.hurtFlashEnd && !dead) draw(r, tex, findClip("sparks"), (int)(now / 20u), head.at.x, head.at.y, head.mirror, true);
    }
    return true;
}

void BossBuilder::renderBrontosWaves(SDL_Renderer* r, int camX, int camY) const {
    for (size_t i = 0; i < m_bosses.size() && i < m_bossTextures.size(); ++i) {
        if (!m_bossTextures[i] || m_bosses[i].type != BossType::SHAFT_BRONTOS) continue;
        for (const BossHazard& h : m_hazards) {
            if (h.source != BossAttackKind::SHOCKWAVE || h.warn > 0.0f) continue;
            draw(r, *m_bossTextures[i], findClip("wave"), (int)(FrameClock::now() / 20u),
                 h.x + h.w * 0.5f - camX, h.y + h.h - camY, h.vx < 0.0f, true);
        }
    }
}
