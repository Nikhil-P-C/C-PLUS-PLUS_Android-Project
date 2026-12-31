#include "level/ForeGroundBuilder.h"

void ForeGroundBuilder::init(const std::vector<ForeGroundElement>& elements) {
    m_textures.clear();
    m_elements = elements;
}

void ForeGroundBuilder::render(SDL_Renderer* renderer) {
    for (const auto& element : m_elements) drawLayer(renderer, element, m_textures, false);
}
