//
// Created by LENOVO on 13-08-2026.
//

#pragma once
#include "utils/utils.h"
#include <unordered_map>
namespace {
    inline void logUnknownToken(const char* what, std::string_view token) {
        LOGE("could not find %s for: %.*s", what, (int)token.size(), token.data());
    }

    SpriteType toSpriteType(std::string_view stringSpriteType){
        static const std::unordered_map<std::string_view,SpriteType> map ={
                {"STONE_BRICK_WALL",SpriteType::STONE_BRICK_WALL},
                {"WOODEN_SHAFT_WALL",SpriteType::WOODEN_SHAFT_WALL},
                {"MOSS_WALL",SpriteType::MOSS_WALL},

                {"GREEN_GRASS_GROUND",SpriteType::GREEN_GRASS_GROUND},
                {"ORANGE_GRASS_GROUND",SpriteType::ORANGE_GRASS_GROUND},
                {"PINK_GRASS_GROUND",SpriteType::PINK_GRASS_GROUND},
                {"BRICK_GROUND",SpriteType::BRICK_GROUND},

                {"CLAY_BLOCK",SpriteType::CLAY_BLOCK},
                {"STONE_BLOCK",SpriteType::STONE_BLOCK},
                {"WAX_BLOCK",SpriteType::WAX_BLOCK},
                {"GOLD_BLOCK",SpriteType::GOLD_BLOCK},

                {"GOLD_PLATFORM",SpriteType::GOLD_PLATFORM},
                {"WOODEN_PLATFORM",SpriteType::WOODEN_PLATFORM},
                {"STONE_PLATFORM",SpriteType::STONE_PLATFORM},
        };
        const auto& it = map.find(stringSpriteType);
        if(it == map.end()){
            logUnknownToken("spriteType",stringSpriteType);
            return SpriteType::COUNT;
        }
        return it->second;
    }
    ColliderType toColliderType(std::string_view stringColliderType){
        static const std::unordered_map<std::string_view,ColliderType> map{
                {"SOLID", ColliderType::SOLID},
                {"ONE_WAY",ColliderType::ONE_WAY},
                {"TRIGGER",ColliderType::TRIGGER}
        };
        const auto& it = map.find(stringColliderType);
        if(it == map.end()){
            logUnknownToken("colliderType",stringColliderType);
            return ColliderType::NONE;
        }
        return it->second;
    }

    BlockType toBlockType(std::string_view stringBlockType){
        static const std::unordered_map<std::string_view ,BlockType> map{
                {"CLAY",BlockType::CLAY},
                {"STONE",BlockType::STONE},
                {"WAX",BlockType::WAX},
                {"GOLD",BlockType::GOLD}
        };
        const auto& it = map.find(stringBlockType);
        if(it == map.end()){
            logUnknownToken("blockType",stringBlockType);
            return BlockType::NONE;
        }
        return it->second;
    }

    BlockVariant toBlockVariant(std::string_view stringBlockVariant){
        static const std::unordered_map<std::string_view ,BlockVariant> map{
                {"SINGLE",BlockVariant::SINGLE},
                {"VERTICAL",BlockVariant::VERTICAL},
                {"HORIZONTAL",BlockVariant::HORIZONTAL},
                {"BLOCK",BlockVariant::BLOCK},
        };
        const auto& it = map.find(stringBlockVariant);
        if(it == map.end()){
            logUnknownToken("blockVariant",stringBlockVariant);
            return BlockVariant::NONE;
        }
        return it->second;
    }

    FruitType toFruitType(std::string_view stringFruitType){
        static const std::unordered_map<std::string_view ,FruitType> map{
                {"BANANA",FruitType::BANANA},
                {"APPLE",FruitType::APPLE},
                {"ORANGE",FruitType::ORANGE},
                {"STRAWBERRY",FruitType::STRAWBERRY},
        };
        const auto& it = map.find(stringFruitType);
        if(it == map.end()){
            logUnknownToken("fruitType",stringFruitType);
            return FruitType::NONE;
        }
        return it->second;
    }

    BackGroundType toBackGroundType(std::string_view stringBackGroundType){
        static const std::unordered_map<std::string_view ,BackGroundType> map{
                {"GREENERY_SKY",BackGroundType::GREENERY_SKY},
                {"GREENERY_MOUNTAINS",BackGroundType::GREENERY_MOUNTAINS},
                {"GREENERY_TREES",BackGroundType::GREENERY_TREES},
                {"MEADOWS_SKY",BackGroundType::MEADOWS_SKY},
                {"MEADOWS_CLOUD",BackGroundType::MEADOWS_CLOUD},
                {"MEADOWS_FAR_PLAIN",BackGroundType::MEADOWS_FAR_PLAIN},
                {"MEADOWS_FLOWER_FIELD",BackGroundType::MEADOWS_FLOWER_FIELD},
                {"CAVE_SKY",BackGroundType::CAVE_SKY},
                {"CAVE_FAR_OBJECT1",BackGroundType::CAVE_FAR_OBJECT1},
                {"CAVE_FAR_LIGHT1",BackGroundType::CAVE_FAR_LIGHT1},
                {"CAVE_FAR_OBJECT2",BackGroundType::CAVE_FAR_OBJECT2},
                {"CAVE_FAR_LIGHT2",BackGroundType::CAVE_FAR_LIGHT2},
                {"CAVE_FAR_OBJECT3",BackGroundType::CAVE_FAR_OBJECT3},
                {"CAVE_FAR_OBJECT4",BackGroundType::CAVE_FAR_OBJECT4},
                {"CAVE_FAR_LIGHT3",BackGroundType::CAVE_FAR_LIGHT3},
                {"CAVE_FAR_OBJECT5",BackGroundType::CAVE_FAR_OBJECT5},
                {"SNOWY_SKY",BackGroundType::SNOWY_SKY},
                {"SNOWY_MOUNTAIN",BackGroundType::SNOWY_MOUNTAIN},
                {"SNOWY_FAR_RIDGE1",BackGroundType::SNOWY_FAR_RIDGE1},
                {"SNOWY_FAR_RIDGE2",BackGroundType::SNOWY_FAR_RIDGE2},
                {"SNOWY_FAR_RIDGE3",BackGroundType::SNOWY_FAR_RIDGE3},
                {"SNOWY_FAR_OBJECT1",BackGroundType::SNOWY_FAR_OBJECT1},
                {"SNOWY_FAR_OBJECT2",BackGroundType::SNOWY_FAR_OBJECT2},
                {"SNOWY_FAR_OBJECT3",BackGroundType::SNOWY_FAR_OBJECT3},
                {"SNOWY_FAR_OBJECT4",BackGroundType::SNOWY_FAR_OBJECT4},
                {"SUNFLOWER_SKY",BackGroundType::SUNFLOWER_SKY},
                {"SUNFLOWER_CLOUDS",BackGroundType::SUNFLOWER_CLOUDS},
                {"SUNFLOWER_FAR_RIDGE",BackGroundType::SUNFLOWER_FAR_RIDGE},
                {"SUNFLOWER_FAR_OBJECT1",BackGroundType::SUNFLOWER_FAR_OBJECT1},
                {"SUNFLOWER_FAR_OBJECT2",BackGroundType::SUNFLOWER_FAR_OBJECT2},
                {"SUNFLOWER_FAR_OBJECT3",BackGroundType::SUNFLOWER_FAR_OBJECT3}


        };
        const auto& it = map.find(stringBackGroundType);
        if(it == map.end()){
            logUnknownToken("backGroundType",stringBackGroundType);
            return BackGroundType::NONE;
        }
        return it->second;
    }

    ForeGroundType toForeGroundType(std::string_view stringForeGroundType){
        static const std::unordered_map<std::string_view ,ForeGroundType> map{
                {"GREENERY_NEAR_OBJECT",ForeGroundType::GREENERY_NEAR_OBJECT},
                {"GREENERY_NEAR_GRASS",ForeGroundType::GREENERY_NEAR_GRASS},
                {"MEADOWS_NEAR_FLOWERS",ForeGroundType::MEADOWS_NEAR_FLOWERS},
                {"CAVE_NEAR_OBJECT",ForeGroundType::CAVE_NEAR_OBJECT},
                {"SUNFLOWER_NEAR_OBJECT",ForeGroundType::SUNFLOWER_NEAR_OBJECT}



        };
        const auto& it = map.find(stringForeGroundType);
        if(it == map.end()){
            logUnknownToken("ForeGroundType",stringForeGroundType);
            return ForeGroundType::NONE;
        }
        return it->second;
    }

    EnemyType toEnemyType(std::string_view stringEnemyType){
        static const std::unordered_map<std::string_view ,EnemyType> map{
                {"SPIDER_CHILD",EnemyType::SPIDER_CHILD},
                {"MOSS_GLOW_WORM",EnemyType::MOSS_GLOW_WORM},
                {"MOSS_BAT",EnemyType::MOSS_BAT},
                {"SINNERS_CHILD",EnemyType::SINNERS_CHILD},
                {"CAVE_PREDATOR",EnemyType::CAVE_PREDATOR},
                {"CAVE_RAT",EnemyType::CAVE_RAT},
                {"SHAFTS_RAPTOR",EnemyType::SHAFTS_RAPTOR},
                {"GIANT_BATS",EnemyType::GIANT_BATS},
                {"SHAFTS_WORKER",EnemyType::SHAFTS_WORKER},
                {"ANKYLOSAURUS_CHILD",EnemyType::ANKYLOSAURUS_CHILD},
                {"HUNTER_RAPTOR",EnemyType::HUNTER_RAPTOR},
                {"HUNTER_EAGLE",EnemyType::HUNTER_EAGLE},
                {"PREDATOR_THEROPOD",EnemyType::PREDATOR_THEROPOD},
                {"THEROPOD_CHILD",EnemyType::THEROPOD_CHILD},
                {"PREDATOR_CAT",EnemyType::PREDATOR_CAT},
                {"MOUNTAIN_CAT",EnemyType::MOUNTAIN_CAT},
                {"CROCODYLOMORPH",EnemyType::CROCODYLOMORPH},
                {"TARBOSAURUS_CHILD",EnemyType::TARBOSAURUS_CHILD},
                {"TYRANNOSAURUS_REX_CHILD",EnemyType::TYRANNOSAURUS_REX_CHILD},
                {"ALBERTOSAURUS",EnemyType::ALBERTOSAURUS},
                {"DASPELTOSAURUS",EnemyType::DASPELTOSAURUS}
        };
        const auto& it = map.find(stringEnemyType);
        if(it == map.end()){
            logUnknownToken("enemyType",stringEnemyType);
            return EnemyType::NONE;
        }
        return it->second;
    }

    TrapType toTrapType(std::string_view stringTrapType){
        static const std::unordered_map<std::string_view ,TrapType> map{
                {"FALLING_PLATFORM",TrapType::FALLING_PLATFORM},
                {"FAN",TrapType::FAN},
                {"FIRE",TrapType::FIRE},
                {"MOVING_PLATFORM_BROWN",TrapType::MOVING_PLATFORM_BROWN},
                {"MOVING_PLATFORM_GREY",TrapType::MOVING_PLATFORM_GREY},
                {"ROCK_HEAD",TrapType::ROCK_HEAD},
                {"SAW",TrapType::SAW},
                {"SPIKE_HEAD",TrapType::SPIKE_HEAD},
                {"SPIKE_BALL",TrapType::SPIKE_BALL},
                {"SPIKES",TrapType::SPIKES},
                {"TRAMPOLINE",TrapType::TRAMPOLINE}
        };
        const auto& it = map.find(stringTrapType);
        if(it == map.end()){
            logUnknownToken("trapType",stringTrapType);
            return TrapType::NONE;
        }
        return it->second;
    }
    TrapStatus toTrapStatus(std::string_view stringTrapStatus){
        static const std::unordered_map<std::string_view ,TrapStatus> map{
                {"IDLE",TrapStatus::IDLE},
                {"HIT",TrapStatus::HIT},
                {"ON",TrapStatus::ON},
                {"OFF",TrapStatus::OFF},
                {"TRIGGERED",TrapStatus::TRIGGERED}
        };
        const auto& it = map.find(stringTrapStatus);
        if(it == map.end()){
            logUnknownToken("trapStatus",stringTrapStatus);
            return TrapStatus::NONE;
        }
        return it->second;
    }
    TrapOrientation toTrapOrientation(std::string_view stringOrientation){
        static const std::unordered_map<std::string_view ,TrapOrientation> map{
                {"UP",TrapOrientation::UP},
                {"RIGHT",TrapOrientation::RIGHT},
                {"DOWN",TrapOrientation::DOWN},
                {"LEFT",TrapOrientation::LEFT}
        };
        const auto& it = map.find(stringOrientation);
        if(it == map.end()){
            logUnknownToken("trapOrientation",stringOrientation);
            return TrapOrientation::UP;
        }
        return it->second;
    }
    PathAxis toPathAxis(std::string_view stringPathAxis){
        static const std::unordered_map<std::string_view ,PathAxis> map{
                {"AUTO",PathAxis::AUTO},
                {"VERTICAL",PathAxis::VERTICAL},
                {"HORIZONTAL",PathAxis::HORIZONTAL},
                {"CIRCLE",PathAxis::CIRCLE}
        };
        const auto& it = map.find(stringPathAxis);
        if(it == map.end()){
            logUnknownToken("pathAxis",stringPathAxis);
            return PathAxis::NONE;
        }
        return it->second;
    }
    PathShape toPathShape(std::string_view stringPathShape){
        static const std::unordered_map<std::string_view ,PathShape> map{
                {"RECT",PathShape::RECT},
                {"LINE",PathShape::LINE},
                {"ARC",PathShape::ARC},
                {"CIRCLE",PathShape::CIRCLE}
        };
        const auto& it = map.find(stringPathShape);
        if(it == map.end()){
            logUnknownToken("pathShape",stringPathShape);
            return PathShape::NONE;
        }
        return it->second;
    }
    CheckPointAni toCheckPointAniType(std::string_view stringCheckPointAniType){
        static const std::unordered_map<std::string_view ,CheckPointAni> map{
                {"NO_FLAG",CheckPointAni::NO_FLAG},
                {"FLAG_OUT",CheckPointAni::FLAG_OUT},
                {"FLAG_IDLE",CheckPointAni::FLAG_IDLE},
        };
        const auto& it = map.find(stringCheckPointAniType);
        if(it == map.end()){
            logUnknownToken("checkPointAniType",stringCheckPointAniType);
            return CheckPointAni::NONE;
        }
        return it->second;
    }

}
static inline DecorSet toDecorSet(const std::string& s){
    if(s == "MOSS_CAVE")    return DecorSet::MOSS_CAVE;
    if(s == "STONE_CAVE")   return DecorSet::STONE_CAVE;
    if(s == "WOODEN_SHAFT") return DecorSet::WOODEN_SHAFT;
    if(s == "PLAINS")       return DecorSet::PLAINS;
    if(s == "WOODS")        return DecorSet::WOODS;
    if(s == "MOUNTAIN")     return DecorSet::MOUNTAIN;
    if(s == "PEAK")         return DecorSet::PEAK;
    if(s == "ALIEN")        return DecorSet::ALIEN;
    return DecorSet::AUTO;
}
