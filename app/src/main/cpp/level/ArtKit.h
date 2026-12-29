// Level art: the parallax planes, terrain atlas and platform set pieces of one level.
#pragma once
#include <SDL3/SDL.h>
#include <map>
#include <string>
#include <vector>

class ArtKit {
public:
    enum class Pass { BACK, FLOOR, FRONT };
    struct View {
        float camX, camY;      // this frame's camera (rounded)
        float centerCamX;      // camera x in the middle of the level: the art is composed around it
        float lowestCamY;      // camera y when it rests on the level floor
        float floorY;          // world y of the walkable floor
        bool  alternate;       // overcast / eclipse version of the sky
        bool  boss;            // boss level: no vertical parallax, everything as before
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
