//
// Created by LENOVO on 24-12-2026.
//
#include "level/ArtKit.h"
#include "utils/utils.h"
#include <SDL3_image/SDL_image.h>
#include <algorithm>
#include <cmath>

namespace {
    enum class Plane { BACK, GROUND, FLOOR, FRONT, FRAME };
    struct Layer {
        const char* file; const char* alt; float speed; Plane plane;
        int fw, fh, cols, frames, frameMs;
        int ox, oy;                   // position of an animated sprite inside the 800x288 plane
        float drift, bob;             // px per second / px, in art pixels
        int travel;                   // extra height of a tall layer (vertical ascent)
    };
    struct Kit { const char* name; float floorRow; const Layer* layers; int count; };
#include "level/ArtKitData.inl"

    constexpr float SCREEN_W = 1600.0f, SCREEN_H = 720.0f;
    constexpr float ART_W = 800.0f, ART_H = 288.0f, ART_SCALE = 2.5f;   // 288 * 2.5 = 720
    constexpr float CLIMB_PX = 3840.0f;                                 // height of the Preacher ascent
    // Vertical parallax (not in boss levels): a layer slides down by  climb * PARALLAX_Y * its x speed.
    constexpr float PARALLAX_Y = 0.25f;                                 // raise for a stronger effect
    constexpr float PARALLAX_Y_CLIMB = 720.0f;                          // no further slide after this much climb
    constexpr float FRAME_FADE_FROM = 120.0f, FRAME_FADE_PX = 280.0f;   // framing foreground: fade over this climb

    int kitForLevel(int level) {
        const char* n = nullptr;
        switch (level) {
            case 1: case 2: case 4: case 11: case 12: n = "moss"; break;
            case 5: case 13: case 14:                 n = "stone"; break;
            case 6: case 15: case 16:                 n = "shaft"; break;
            case 3:                                   n = "meadows"; break;
            case 7: case 17:                          n = "plains"; break;
            case 18:                                  n = "sunflower"; break;
            case 8: case 19: case 20:                 n = "woods"; break;
            case 9: case 21: case 22:                 n = "mountain"; break;
            case 10:                                  n = "peak_early"; break;
            case 23:                                  n = "peak_boss"; break;
            default: return -1;       // level 0 and the alien branch have no new art
        }
        for (int i = 0; i < (int)(sizeof(k_kits) / sizeof(Kit)); ++i)
            if (SDL_strcmp(k_kits[i].name, n) == 0) return i;
        return -1;
    }

    SDL_Texture* load(SDL_Renderer* r, const std::string& path) {
        SDL_Texture* t = IMG_LoadTexture(r, path.c_str());     // relative paths read from the APK assets
        if (!t) LOGI("new art missing: %s (%s)", path.c_str(), SDL_GetError());
        else SDL_SetTextureScaleMode(t, SDL_SCALEMODE_NEAREST);
        return t;
    }
}

void ArtKit::unload() {
    for (SDL_Texture* t : m_tex) if (t) SDL_DestroyTexture(t);
    for (SDL_Texture* t : m_alt) if (t) SDL_DestroyTexture(t);
    if (m_terrain) SDL_DestroyTexture(m_terrain);
    for (auto& p : m_pieces) if (p.second) SDL_DestroyTexture(p.second);
    m_pieces.clear();
    m_tex.clear(); m_alt.clear(); m_terrain = nullptr; m_kit = -1; m_name.clear();
}

bool ArtKit::setLevel(SDL_Renderer* r, int level) {
    const int kit = kitForLevel(level);
    if (kit == m_kit) return available();          // respawn / same biome: already loaded
    unload();
    if (kit < 0) return false;
    const Kit& k = k_kits[kit];
    const std::string dir = std::string("NewArt/") + k.name + "/";
    m_kit = kit; m_name = k.name;
    m_terrain = load(r, dir + "terrain.png");
    for (int i = 0; i < k.count; ++i) {
        m_tex.push_back(load(r, dir + k.layers[i].file));
        m_alt.push_back(k.layers[i].alt ? load(r, dir + k.layers[i].alt) : nullptr);
    }
    return available();
}

void ArtKit::draw(SDL_Renderer* r, Pass pass, const View& v) const {
    if (m_kit < 0) return;
    const Kit& k = k_kits[m_kit];
    // ALIGNMENT: the art's floor row has to land on the level's floor when the camera rests on it.
    // The art is scaled up just enough (2.5x or a little more) for that and to still cover the screen.
    const float floorScreen = v.floorY - v.lowestCamY;
    const float s = std::max(ART_SCALE, floorScreen / k.floorRow);
    const float top = std::round(floorScreen - k.floorRow * s);       // <= 0
    const float climbed = v.lowestCamY - v.camY;                      // > 0 when the camera is above the floor view
    const float lift = v.climbs ? std::clamp(climbed / CLIMB_PX, 0.0f, 1.0f) : 0.0f;
    const Uint64 ticks = SDL_GetTicks();
    const float seconds = (float)(ticks % 3600000u) * 0.001f;

    for (int i = 0; i < k.count; ++i) {
        const Layer& l = k.layers[i];
        const bool mine = pass == Pass::BACK  ? (l.plane == Plane::BACK || l.plane == Plane::GROUND)
                                              : pass == Pass::FLOOR ? l.plane == Plane::FLOOR
                                                                    : (l.plane == Plane::FRONT || l.plane == Plane::FRAME);
        if (!mine) continue;
        SDL_Texture* tex = (v.alternate && m_alt[i]) ? m_alt[i] : m_tex[i];
        if (!tex) continue;

        SDL_FRect src{0.0f, 0.0f, (float)l.fw, (float)l.fh};
        if (l.frames > 1) {
            const int f = (int)((ticks / (Uint64)l.frameMs) % (Uint64)l.frames);
            src.x = (float)(l.fw * (f % l.cols));
            src.y = (float)(l.fh * (f / l.cols));
        }
        if (l.travel > 0) { src.y = std::round((1.0f - lift) * (float)l.travel); src.h = ART_H; }

        float x = (float)l.ox, y = (float)l.oy;                        // art pixels inside the plane
        if (l.drift != 0.0f) x = std::fmod(x + l.drift * seconds, ART_W);
        if (l.bob > 0.0f) y += l.bob * std::sin(seconds * 1.5707963f); // 4 s period

        // Far planes stay locked to the screen vertically (so no edge can ever show);
        // whatever stands on the ground moves with the ground.
        // The framing foreground (vines, rocks, beams) stays behind at the floor when the player climbs,
        // instead of riding along with the camera. Boss levels keep it locked as before.
        const bool frame = l.plane == Plane::FRAME && !v.boss;
        const bool onGround = l.plane == Plane::GROUND || l.plane == Plane::FLOOR || l.plane == Plane::FRONT || frame;
        // its hanging parts would float in mid-air once it slides down, so it also fades with the climb
        const float fade = frame ? 1.0f - std::clamp((climbed - FRAME_FADE_FROM) / FRAME_FADE_PX, 0.0f, 1.0f) : 1.0f;
        if (fade <= 0.0f) continue;
        SDL_SetTextureAlphaModFloat(tex, fade);
        // far planes: the deeper (slower) the layer, the less it follows the climb; the sky (speed 0) stays put
        const float slide = (!onGround && !v.boss && l.plane == Plane::BACK)
                            ? std::round(std::clamp(climbed, 0.0f, PARALLAX_Y_CLIMB) * PARALLAX_Y * l.speed) : 0.0f;
        const float dy = top + y * s + (onGround ? climbed : slide);
        const float dw = src.w * s, dh = src.h * s;
        if (dy >= SCREEN_H || dy + dh <= 0.0f) continue;

        const float period = (l.fw == 400 && l.ox == 0 ? 400.0f : ART_W) * s;   // embers repeat every 400
        float left = (SCREEN_W - ART_W * s) * 0.5f - (v.camX - v.centerCamX) * l.speed + x * s;
        left = std::fmod(std::round(left), period);
        if (left > 0.0f) left -= period;
        for (; left < SCREEN_W; left += period) {
            const SDL_FRect dst{std::floor(left), dy, std::ceil(dw), std::ceil(dh)};
            if (dst.x + dst.w <= 0.0f) continue;
            SDL_RenderTexture(r, tex, &src, &dst);
            // A full-screen plane that slid down would show its top edge: continue it upwards, mirrored.
            if (slide > 0.0f && l.fh >= (int)ART_H && l.oy == 0 && dst.y > 0.0f) {
                const float rows = std::min(src.h, std::ceil(dst.y / s));
                const SDL_FRect above{src.x, src.y, src.w, rows};
                const SDL_FRect up{dst.x, dst.y - rows * s, dst.w, rows * s};
                SDL_RenderTextureRotated(r, tex, &above, &up, 0.0, nullptr, SDL_FLIP_VERTICAL);
            }
        }
    }

    // Kits with a painted floor have no scenery drawn for BELOW it. Once the camera climbs and the floor
    // scrolls away, shade that strip instead of showing the raw bottom rows of the far planes.
    const bool paintedFloor = [&]{ for (int i = 0; i < k.count; ++i) if (k.layers[i].plane == Plane::FLOOR) return true; return false; }();
    if (pass == Pass::BACK && paintedFloor && climbed > 0.0f) {
        const float a = 0.92f * std::min(climbed / 160.0f, 1.0f);
        const float y0 = floorScreen - 24.0f * s, y1 = floorScreen + 8.0f * s;
        const SDL_FColor none{0.07f, 0.08f, 0.11f, 0.0f}, dark{0.07f, 0.08f, 0.11f, a};
        const SDL_Vertex q[] = {{{0, y0}, none, {0, 0}}, {{SCREEN_W, y0}, none, {0, 0}},
                                {{SCREEN_W, y1}, dark, {0, 0}}, {{0, y1}, dark, {0, 0}},
                                {{0, SCREEN_H}, dark, {0, 0}}, {{SCREEN_W, SCREEN_H}, dark, {0, 0}}};
        const int idx[] = {0, 1, 2, 0, 2, 3, 3, 2, 5, 3, 5, 4};
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        SDL_RenderGeometry(r, nullptr, q, 6, idx, y1 < SCREEN_H ? 12 : 6);
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    }
}

bool ArtKit::drawPlatform(SDL_Renderer* r, int type, int width, float x, float y) {
    if (m_kit < 0 || type < 0 || type > 2 || width <= 0) return false;
    const int key = width * 4 + type;
    auto it = m_pieces.find(key);
    if (it == m_pieces.end()) {                                   // loaded once; a missing file is remembered too
        static const char* const names[] = {"wooden", "stone", "gold"};
        const std::string path = "NewArt/" + m_name + "/pf_" + names[type] + "_" + std::to_string(width) + ".png";
        it = m_pieces.emplace(key, load(r, path)).first;
    }
    SDL_Texture* tex = it->second;
    if (!tex) return false;
    int top = 0;
    for (const PieceTop& p : k_pieceTops) if (m_name == p.kit) top = p.top[type];
    constexpr float PX = 4.0f;                                    // same pixel size as the terrain tiles
    float w = 0.0f, h = 0.0f;
    SDL_GetTextureSize(tex, &w, &h);
    const SDL_FRect dst{std::round(x - 16.0f * PX), std::round(y - (float)top * PX), w * PX, h * PX};
    SDL_RenderTexture(r, tex, nullptr, &dst);
    return true;
}
