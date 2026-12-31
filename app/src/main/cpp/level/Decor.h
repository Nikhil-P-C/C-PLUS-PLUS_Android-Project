//
// Created by LENOVO on 23-12-2026.
//
//
// Decorative level details: non-solid props placed anywhere with 'O' records.
// Any slash (or the beam) breaks one; a DOWN slash also pogos off it.
// Art: assets/Relics/<set>/<id>/*.png, one set per art folder (X SET).
//
#pragma once
#include <map>
#include <string>
#include <vector>
#include <SDL3/SDL.h>

// sheet row = enum value, so keep the order in step with the PNG

constexpr int   DECOR_VARIANTS = 12;       // 1-8 props, 9-12 monuments
constexpr float DECOR_CELL     = 32.0f;    // px in the sheet
constexpr float DECOR_SIZE     = 64.0f;    // px in the world (the x/y box of an 'O' line)
constexpr float RELIC_WAKE_RADIUS = 360.0f;   // monument turns active inside this circle (world px)
constexpr float RELIC_SLEEP_EXTRA = 40.0f;    // and goes idle this much further out, so it cannot flicker on the edge
constexpr float RELIC_SCALE    = 2.5f;     // relic art pixel -> world px (same pixel size as the scenery)

struct Decor {
    float x = 0.0f, y = 0.0f;   // top-left in world px
    int   variant = 0;          // 0..DECOR_VARIANTS-1
    bool  flip = false;
    bool  broken = false;
    int   breakOverride = -1;   // level file: -1 = default, 0 = UNBREAKABLE, 1 = BREAKABLE
    // filled in by DecorBuilder
    enum class State { IDLE, AWAKEN, ACTIVE, BREAKING, BROKEN };
    State state = State::IDLE;
    bool  breakable = true, monument = false, inRange = false, brokeActive = false;
    float t = 0.0f;             // seconds in the current state
    std::string speaker;        // monument dialog, from 'SAY SPEAKER page|page' on the level line
    std::vector<std::string> lines;
    SDL_FRect box{0, 0, 0, 0};  // hit / interaction box, world px
};

class DecorBuilder {
public:
    void init(const std::vector<Decor>& decor, const std::string& artSet);
    ~DecorBuilder() { freeTextures(); }
    void update(float dt);
    void setPlayer(const SDL_FRect& player);      // monuments wake when the player is near, rest when they leave
    static SDL_FRect reach(const Decor& d){ return {d.box.x - 48.0f, d.box.y - 32.0f, d.box.w + 96.0f, d.box.h + 64.0f}; }
    const std::vector<Decor>& decor() const { return m_decor; }
    void render(SDL_Renderer* renderer);
    // Breaks every intact prop touching `box`. Returns how many broke; hitX/hitY = centre of the last one.
    int  breakTouching(const SDL_FRect& box, float& hitX, float& hitY);
    const std::vector<Decor>& getDecor() const { return m_decor; }
    static SDL_FRect hitBox(const Decor& d){ return d.box; }
private:
    std::vector<Decor> m_decor;
    const void* m_relics = nullptr;               // this level's relic table, null = old sheet
    std::string m_relicDir;
    std::map<std::string, SDL_Texture*> m_tex;
    float m_time = 0.0f;
    SDL_Texture* relicTexture(SDL_Renderer* r, const char* id, const char* sheet);
    void renderRelic(SDL_Renderer* r, const Decor& d, float camX, float camY);
    void freeTextures();
};

