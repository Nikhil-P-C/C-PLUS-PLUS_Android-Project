#pragma once
// Foreground layers: the 'Y' lines of the level file. Same record format as the background.
#include "level/BackGroundBuilder.h"

using ForeGroundElement = BackGroundElement;

class ForeGroundBuilder {
public:
    void init(const std::vector<ForeGroundElement>& elements);
    void render(SDL_Renderer* renderer);
private:
    std::vector<ForeGroundElement> m_elements;
    LayerTextures m_textures;
};
