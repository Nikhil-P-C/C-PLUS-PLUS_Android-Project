//
// Created by LENOVO on 17-07-2026.
//
#pragma once
#include <vector>
#include "utils/utils.h"
#include "level/BackGroundBuilder.h"   // LayerTextures
#define LOG_TAG "GroundShapeBuilder"

struct LevelGround{
    float x;
    float y;
    float w;
    float h;
    SpriteType spriteType;
    ColliderType colliderType;
    LevelGround(float x, float y, float w, float h, SpriteType spriteType, ColliderType colliderType):
            x(x),y(y),w(w),h(h),spriteType(spriteType),colliderType(colliderType){}
};
struct GroundTile{
    float x;
    float y;
    float w;
    float h;
    SpriteType spriteType;
    SpriteVariant variant =SpriteVariant::NONE;
    SDL_FRect src;
    GroundTile(float x, float y, float w, float h, SpriteType sprite, SpriteVariant variant, SDL_FRect src):
            x(x),y(y),w(w),h(h),spriteType(sprite),variant(variant),src(src){
    }
};
enum class EdgeType{
    TOP,
    BOTTOM,
    LEFT,
    RIGHT
};
struct CollisionEdge{
    SDL_FRect rect;
    EdgeType type;
};
struct CollisionShape{
    std::vector<CollisionEdge> edges;
};
struct GroundShape{
    std::vector<GroundTile> tiles;
    CollisionShape collision;
};
class GroundShapeBuilder {
public:
    bool hasWallAbove(float x,float y,const std::vector<LevelGround>& grounds,int tileSize,int scale);
    bool hasWallBelow(float x,float y,const std::vector<LevelGround>& grounds,int tileSize,int scale);
    bool hasWallRight(float x,float y,const std::vector<LevelGround>& grounds,int tileSize,int scale);
    bool hasWallLeft(float x,float y,const std::vector<LevelGround>& grounds,int tileSize,int scale);
    GroundShape build(const std::vector<LevelGround>& walls, int tileSize, int scale);
    bool tileExists(float x, float y,const std::vector<LevelGround>& grounds);
    SpriteVariant getVariant(const GroundTile &tile, const std::vector<LevelGround>& grounds);
    GroundShapeBuilder()= default;

    // Art of this level, chosen by 'X SET <folder>': the terrain tile sheet and the platform set pieces.
    void loadArt(SDL_Renderer* renderer, const std::string& set);
    SDL_Texture* tileset() const { return m_tileset; }          // null = the folder has none
    // Set piece for a one-row platform; x, y = screen position of its walkable top-left corner.
    // False = no piece for this type / width: draw it from tiles.
    bool drawPlatformPiece(SDL_Renderer* renderer, SpriteType type, int width, float x, float y);
private:
    GroundShape m_groundShape;
    std::string m_artSet;
    LayerTextures m_textures;
    SDL_Texture* m_tileset = nullptr;


};
