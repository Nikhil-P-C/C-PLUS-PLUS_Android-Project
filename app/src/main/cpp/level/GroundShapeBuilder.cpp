//
// Created by LENOVO on 17-07-2026.
//

#include "GroundShapeBuilder.h"
#include <cmath>



GroundShape GroundShapeBuilder::build(const std::vector<LevelGround> &grounds, int tileSize, int scale) {
    m_groundShape = GroundShape{};

    for(const auto& ground : grounds){
        const int platformWidth = (int)ground.w;
        const int platformHeight = (int)ground.h;
        int widthTiles = platformWidth / tileSize;
        int heightTiles = platformHeight / tileSize;
        for(int i = 0; i< heightTiles; i++){
            for(int j = 0; j< widthTiles;j++){
                float x =ground.x + j * (tileSize * scale);
                float y =ground.y + i* (tileSize * scale);
                float w =tileSize*scale;
                float h =tileSize*scale;
                SpriteVariant variant =SpriteVariant::NONE;
                SDL_FRect src;
                m_groundShape.tiles.emplace_back(x,y,w,h,ground.spriteType,variant,src);
            }

        }
    }
    for (auto& tile : m_groundShape.tiles)
    {
        tile.variant = getVariant(tile,grounds);
        SDL_FRect src = SpriteCollection::getSrcRect(tile.spriteType,tile.variant,tileSize,scale);
        tile.src =src;
    }

    return m_groundShape;
}

bool GroundShapeBuilder::tileExists(float x, float y, const std::vector<LevelGround>& grounds) {


    constexpr float epsilon = 0.01f;

    for(const auto& tile : m_groundShape.tiles)
    {
        if(std::abs(tile.x - x) < epsilon &&
           std::abs(tile.y - y) < epsilon)
        {
            return true;
        }
    }

    return false;
}

SpriteVariant GroundShapeBuilder::getVariant(const GroundTile & tile, const std::vector<LevelGround>& grounds){

    SpriteVariant variant;
    bool hasTop    = tileExists(tile.x, tile.y -tile.h, grounds);
    bool hasBottom = tileExists(tile.x, tile.y + tile.h,grounds);
    bool hasLeft   = tileExists(tile.x - tile.w, tile.y,grounds);
    bool hasRight  = tileExists(tile.x + tile.w, tile.y,grounds);

    // Decide SpriteVariant
    if(!hasTop && hasBottom && hasLeft && !hasRight) variant = SpriteVariant::TOP_RIGHT;
    else if(!hasTop && hasBottom && hasLeft && hasRight)variant=SpriteVariant::TOP;
    else if(!hasTop && hasBottom && !hasLeft && hasRight)variant = SpriteVariant::TOP_LEFT;

    else if(hasTop && hasBottom && !hasLeft && hasRight) variant =SpriteVariant::LEFT;
    else if(hasTop && hasBottom && hasLeft && !hasRight) variant =SpriteVariant::RIGHT;
    else if(!hasTop && !hasBottom && !hasLeft && !hasRight) variant =SpriteVariant::CENTER;

    else if(hasTop && !hasBottom && !hasLeft && hasRight) variant = SpriteVariant::BOTTOM_LEFT;
    else if(hasTop && !hasBottom && hasLeft && hasRight) variant = SpriteVariant::BOTTOM;
    else if(hasTop && !hasBottom && hasLeft && !hasRight) variant = SpriteVariant::BOTTOM_RIGHT;
        // Completely surrounded
    else if(hasTop && hasBottom && hasLeft && hasRight)variant = SpriteVariant::CENTER;
    else if(hasTop && hasBottom && !hasLeft && !hasRight)variant = SpriteVariant::CENTER;
    else if(!hasTop && !hasBottom && hasLeft && hasRight)variant = SpriteVariant::CENTER;
    else if(hasTop && !hasBottom && !hasLeft && !hasRight)variant = SpriteVariant::CENTER;
    else if(!hasTop && hasBottom && !hasLeft && !hasRight)variant = SpriteVariant::CENTER;
    else if(!hasTop && !hasBottom && hasLeft && !hasRight)variant = SpriteVariant::CENTER;
    else if(!hasTop && !hasBottom && !hasLeft && hasRight)variant = SpriteVariant::CENTER;
    else{
        variant = SpriteVariant::NONE;
    }
    return variant;
}

bool GroundShapeBuilder::hasWallAbove(float x, float y, const std::vector<LevelGround>& grounds,int tileSize,int scale) {
    float checkX = x;
    float checkY = y - (tileSize * scale);
    for(const auto& ground : grounds){
        if(checkX >= ground.x&& checkX < ground.x + ground.w &&
           checkY >=ground.y&& checkY<ground.y+ground.h)
            return true;
    }
    return false;
}

bool GroundShapeBuilder::hasWallBelow(float x, float y, const std::vector<LevelGround>& grounds,int tileSize,int scale) {
    float checkX = x;
    float checkY = y + (tileSize * scale);
    for(const auto& ground : grounds){
        if(checkX >= ground.x&& checkX < ground.x + ground.w &&
           checkY >=ground.y&& checkY<ground.y+ground.h)
            return true;
    }
    return false;
}

bool GroundShapeBuilder::hasWallRight(float x, float y, const std::vector<LevelGround>& grounds,int tileSize,int scale) {
    float checkX = x+ (tileSize * scale);
    float checkY = y;
    for(const auto& ground : grounds){
        if(checkX >= ground.x&& checkX < ground.x + ground.w &&
           checkY >=ground.y&& checkY<ground.y+ground.h)
            return true;
    }
    return false;
}

bool GroundShapeBuilder::hasWallLeft(float x, float y, const std::vector<LevelGround>& grounds,int tileSize,int scale) {
    float checkX = x- (tileSize * scale);
    float checkY = y;
    for(const auto& ground : grounds){
        if(checkX >= ground.x&& checkX < ground.x + ground.w &&
           checkY >=ground.y&& checkY<ground.y+ground.h)
            return true;
    }
    return false;
}

namespace {
    // rows of each set piece that stick out ABOVE the walkable surface: wooden, stone, gold
    struct PieceTop { const char* set; int top[3]; };
    constexpr PieceTop PIECE_TOPS[] = {{"moss", {16, 16, 16}}, {"stone", {28, 28, 28}}, {"shaft", {28, 28, 28}}, {"meadows", {28, 28, 28}}, {"plains", {28, 28, 28}}, {"sunflower", {28, 28, 28}}, {"woods", {12, 12, 12}}, {"mountain", {28, 28, 28}}, {"peak_early", {28, 28, 28}}, {"peak_boss", {28, 28, 28}}};
}

void GroundShapeBuilder::loadArt(SDL_Renderer* renderer, const std::string& set) {
    m_textures.clear();
    m_artSet = set;
    m_tileset = set.empty() ? nullptr : m_textures.get(renderer, "NewArt/" + set + "/terrain.png");
}

bool GroundShapeBuilder::drawPlatformPiece(SDL_Renderer* renderer, SpriteType type, int width, float x, float y) {
    const int kind = type == SpriteType::WOODEN_PLATFORM ? 0
                                                         : type == SpriteType::STONE_PLATFORM  ? 1
                                                                                               : type == SpriteType::GOLD_PLATFORM   ? 2 : -1;
    if (kind < 0 || width <= 0 || m_artSet.empty()) return false;
    static const char* const names[] = {"wooden", "stone", "gold"};
    SDL_Texture* tex = m_textures.get(renderer, "NewArt/" + m_artSet + "/pf_" + names[kind] + "_" + std::to_string(width) + ".png");
    if (!tex) return false;
    int top = 0;
    for (const PieceTop& p : PIECE_TOPS) if (m_artSet == p.set) top = p.top[kind];
    constexpr float PX = 4.0f;                                    // same pixel size as the terrain tiles
    float w = 0.0f, h = 0.0f;
    SDL_GetTextureSize(tex, &w, &h);
    const SDL_FRect dst{std::round(x - 16.0f * PX), std::round(y - (float)top * PX), w * PX, h * PX};
    SDL_RenderTexture(renderer, tex, nullptr, &dst);
    return true;
}
