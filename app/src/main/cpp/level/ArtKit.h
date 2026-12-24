//
// Created by LENOVO on 24-12-2026.
//

// New level art, drawn ALONGSIDE the old art so QA can compare them. Nothing old is replaced.
// ArtKit      : loads and draws the new parallax planes + terrain atlas of one level.
// ArtCompare  : OLD / NEW / SPLIT switch (on-screen button, F2, or right-stick click).
// Build with -DART_COMPARE=OFF to hide the switch (the game then always shows the old art).
#pragma once
#include <SDL3/SDL.h>
#include <map>
#include <string>
#include <vector>

#ifndef ART_COMPARE_ENABLED
#define ART_COMPARE_ENABLED 1
#endif

class ArtKit {
public:
    enum class Pass { BACK, FLOOR, FRONT };
    struct View {
        float camX, camY;      // this frame's camera (rounded)
        float centerCamX;      // camera x in the middle of the level: the art is composed around it
        float lowestCamY;      // camera y when it rests on the level floor
        float floorY;          // world y of the walkable floor
        bool  alternate;       // overcast / eclipse version of the sky
        bool  climbs;          // tall vertical ascent (Preacher): the tall sky layers scroll
    };
    static ArtKit& get() { static ArtKit k; return k; }

    // Loads the kit of this level (frees the previous one). False = level has no new art.
    bool setLevel(SDL_Renderer* r, int level);
    bool available() const { return m_terrain != nullptr; }
    SDL_Texture* terrain() const { return m_terrain; }
    const char* name() const { return m_name.c_str(); }
    void draw(SDL_Renderer* r, Pass pass, const View& v) const;
    // Decorated set piece for a one-row platform. type: 0 wooden, 1 stone, 2 gold; width in art pixels.
    // x, y = screen position of the walkable top-left corner. False = no piece: draw terrain tiles instead.
    bool drawPlatform(SDL_Renderer* r, int type, int width, float x, float y);

private:
    ArtKit() = default;
    void unload();
    int m_kit = -1;
    std::string m_name;
    SDL_Texture* m_terrain = nullptr;
    std::vector<SDL_Texture*> m_tex, m_alt;
    std::map<int, SDL_Texture*> m_pieces;      // key: width * 4 + type
};

class ArtCompare {
public:
    enum class Mode { OLD, NEW, SPLIT };
    static ArtCompare& get() { static ArtCompare c; return c; }

    Mode mode() const { return m_mode; }
    float splitX() const { return m_split; }
    // true = the event belonged to the art switch and must not reach the game
    bool handleEvent(SDL_Renderer* r, const SDL_Event& e);
    // switch button, divider and labels; call last in the game's render
    void drawOverlay(SDL_Renderer* r, const char* kitName, bool available);
    void setMode(Mode m) { m_mode = m; }

private:
    ArtCompare() = default;
    bool press(float x, float y);
    void cycle() { m_mode = static_cast<Mode>((static_cast<int>(m_mode) + 1) % 3); m_drag = false; }
    Mode m_mode = Mode::OLD;          // old art stays the default until QA approves
    float m_split = 800.0f;
    bool m_drag = false;
    bool m_available = false;
    Uint64 m_seen = 0;                // last time the game drew the button
};
