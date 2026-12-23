//
// Created by LENOVO on 23-12-2026.
//
//
// Decorative level details: non-solid props placed anywhere with 'O' records.
// Any slash (or the beam) breaks one; a DOWN slash also pogos off it.
// Art: assets/Decor/decor_sheet.png, 32x32 cells, one ROW per level set, one COLUMN per variant.
//
#pragma once
#include <vector>
#include <SDL3/SDL.h>

// sheet row = enum value, so keep the order in step with the PNG
enum class DecorSet {
    MOSS_CAVE = 0,
    STONE_CAVE,
    WOODEN_SHAFT,
    PLAINS,
    WOODS,
    MOUNTAIN,
    PEAK,
    ALIEN,
    AUTO            // pick from the level's background art
};

constexpr int   DECOR_VARIANTS = 4;
constexpr float DECOR_CELL     = 32.0f;    // px in the sheet
constexpr float DECOR_SIZE     = 64.0f;    // px in the world

struct Decor {
    float x = 0.0f, y = 0.0f;   // top-left in world px
    int   variant = 0;          // 0..DECOR_VARIANTS-1
    bool  flip = false;
    bool  broken = false;
};

class DecorBuilder {
public:
    void init(const std::vector<Decor>& decor, DecorSet set);
    void update(float dt);
    void render(SDL_Renderer* renderer);
    // Breaks every intact prop touching `box`. Returns how many broke; hitX/hitY = centre of the last one.
    int  breakTouching(const SDL_FRect& box, float& hitX, float& hitY);
    const std::vector<Decor>& getDecor() const { return m_decor; }
    static SDL_FRect hitBox(const Decor& d){ return {d.x + 8.0f, d.y + 8.0f, DECOR_SIZE - 16.0f, DECOR_SIZE - 8.0f}; }
private:
    struct Shard { SDL_FRect src; float x, y, vx, vy, angle, spin, life; };
    void spawnShards(const Decor& d);
    std::vector<Decor> m_decor;
    std::vector<Shard> m_shards;
    int m_row = 0;
};

