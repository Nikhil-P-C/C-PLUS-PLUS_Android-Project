#pragma once
// Background / foreground layers, one per 'X' / 'Y' line of the level file:
//   x y w h parallaxX parallaxY animated file [key=value ...]
#include <SDL3/SDL.h>
#include <map>
#include <string>
#include <vector>

struct BackGroundElement {
    SDL_FRect rect{0, 0, 0, 0};          // screen position at camera (0,0), and size
    float parallaxFloatX = 0.0f;
    float parallaxFloatY = 0.0f;
    bool  isAnimated = false;
    std::string file;                    // path inside assets/
    std::string mood;                    // CAVE_LIGHT, CAVE, MEADOWS or FOREST: picks particles and ambience
    std::string boss2File;               // shown instead once the boss reaches phase 2
    float cropX = 0.0f, cropY = 0.0f;    // crop=w,h[,x,y]
    float cropW = 0.0f, cropH = 0.0f;    // use only this top-left part of the image (0 = all of it)
    float repeat = 0.0f;                 // tile horizontally with this period (0 = draw once)
    int   frames = 1, cols = 1, frameMs = 40;
    float drift = 0.0f, bob = 0.0f;      // px per second / px up and down
    bool  mirrorUp = false;              // fill above with a mirrored copy when the layer slides down
    bool  overTerrain = false;           // drawn over the ground tiles (painted floor)
    float fadeFromCamY = 0.0f, fadeDistance = 0.0f;      // fade out while the camera climbs above this
    int   travelRows = 0;                // tall texture: show a 288-row window of it ...
    float travelFromCamY = 0.0f, travelDistance = 0.0f;  // ... that moves up as the camera climbs
};

// Loads each file once and frees everything when the builder is re-initialised or destroyed.
class LayerTextures {
public:
    ~LayerTextures() { clear(); }
    SDL_Texture* get(SDL_Renderer* r, const std::string& file);
    void clear();
private:
    std::map<std::string, SDL_Texture*> m_tex;
};

void drawLayer(SDL_Renderer* renderer, const BackGroundElement& e, LayerTextures& textures, bool bossPhase2);

class BackGroundBuilder {
public:
    void init(const std::vector<BackGroundElement>& elements);
    void setShade(float y0, float y1, float camRest) { m_shadeY0 = y0; m_shadeY1 = y1; m_shadeCam = camRest; }
    void render(SDL_Renderer* renderer, bool bossPhase2);
    void renderOverTerrain(SDL_Renderer* renderer);      // lines with over=terrain
private:
    void shade(SDL_Renderer* renderer) const;            // darkens under a painted floor once you climb
    std::vector<BackGroundElement> m_elements;
    LayerTextures m_textures;
    float m_shadeY0 = 0.0f, m_shadeY1 = 0.0f, m_shadeCam = 0.0f;
};
