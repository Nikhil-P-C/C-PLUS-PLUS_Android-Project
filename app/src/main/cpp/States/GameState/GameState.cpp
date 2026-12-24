#include "GameState.h"
#include "States/MenuState/TitleScreenState.h"
#include "States/TransitionState/TransitionState.h"
#include "States/PauseState/PauseState.h"
#include "States/RespawnState/RespawnState.h"
#include "States/ShopState/ShopState.h"
#include "States/DebugState/DebugState.h"
#include "States/HUDOverlayState/HUDOverlayState.h"
#include "utils/utils.h"
#include "utils/Cull.h"
#include <cmath>
#include <algorithm>


//
// Created by LENOVO on 27-04-2026.
//
// the level that follows `level`; the hidden alien branch runs 24 -> 25 -> 26 -> 27 and then returns to where the warp was entered
static int levelAfterCompleting(int level){
    if(!isAlienLevel(level)) return nextLevelAfter(level);
    return (level < ALIEN_LAST_LEVEL) ? level + 1 : PlayerDetail::getInstance().endAlienBranch();
}

GameState::GameState(SDL_Renderer *renderer,int level) {

    this->Name = "GameState";
    SDL_AddEventWatch(HandleBackgroundEvents,this);
    m_renderer = renderer;
    LOGI("gamestate constructor:%p",this);
    m_windowH =GameData::getInstance().getWinHeight();
    m_windowW =GameData::getInstance().getWinWidth();

    m_level = level;
    setLevel(m_level);

    // level music (the menu music only plays in the menus). Same file as before = keeps playing
    // (respawn rebuilds the state), a different level = switches, no file = silence.
    Engine::Get().getAssetManager().playMusicFile(m_levelLoader.getMusicPath(), m_levelLoader.getMusicGain());

    //init player attributes
    m_player.setSize(SPRITE_WIDTH*P_scale-80.00f,SPRITE_HEIGHT*P_scale-35.00f);
    // start at the level's 'S' spawn (setLevel() already stored it in m_respawnX/Y); levels without one keep the old default
    if(m_levelLoader.hasSpawn() || m_spawnOverridden) m_player.setPosition(m_respawnX, m_respawnY, P_scale);
    else                         m_player.setPosition(200.00f,400.00f,P_scale);

    m_player.setSpriteOffset(-40.00f,-20.00f);
    m_player.setSpriteSize(SPRITE_WIDTH*P_scale,SPRITE_HEIGHT*P_scale);
    Camera::getInstance().setSize((float)m_windowW,(float)m_windowH);
    Camera::getInstance().resetShake();      // Camera is a singleton - don't carry shake into a new level

    //font loading
    m_font = TTF_OpenFontIO(m_fontFile, false, 36);
    m_interactableBuilder.setFont(m_font);
    //background sprite loading;
    m_backGround = Engine::Get().getAssetManager().getTexture(TextureType::BG_SKY);
    // m_tileset loading
    m_tileset = Engine::Get().getAssetManager().getTexture(TextureType::TILESET_SPRITE);
    //player sprite loading
    m_yellowSkin = Engine::Get().getAssetManager().getTexture(TextureType::YELLOW_SKIN);
    m_blueSkin  = Engine::Get().getAssetManager().getTexture(TextureType::BLUE_SKIN);
    m_redSkin  = Engine::Get().getAssetManager().getTexture(TextureType::RED_SKIN);
    m_greenSkin  = Engine::Get().getAssetManager().getTexture(TextureType::GREEN_SKIN);

    //from player static data
    if(PlayerDetail::getInstance().getPlayerSkin() == PlayerSkin::YELLOW)
        m_playerTexture = m_yellowSkin;
    else if(PlayerDetail::getInstance().getPlayerSkin()  == PlayerSkin::BLUE)
        m_playerTexture = m_blueSkin;
    else if(PlayerDetail::getInstance().getPlayerSkin()  == PlayerSkin::RED)
        m_playerTexture = m_redSkin;
    else if(PlayerDetail::getInstance().getPlayerSkin()  == PlayerSkin::GREEN)
        m_playerTexture = m_greenSkin;

    //player name loading
    SDL_Surface* playerNameSurface = TTF_RenderText_Solid(m_font,PlayerDetail::getInstance().getPlayerName().c_str(),
                                                          PlayerDetail::getInstance().getPlayerName().length(),{255,255,255,255});
    m_playerNameTextue = SDL_CreateTextureFromSurface(renderer,playerNameSurface);
    SDL_DestroySurface(playerNameSurface);


}

void GameState::render(SDL_Renderer* renderer)  {

    int camX = (int)std::round(Camera::getInstance().getCamera().x);
    int camY = (int)std::round(Camera::getInstance().getCamera().y);


    // Group 1: background + walls + particles + traps + fruits, all drawn
    // before the player. One offscreen capture, bright-pass + blur applied
    // once to the whole group (see PostProcessor::beginBloomGroup).
    Engine::Get().getPostProcessor().beginBloomGroup(m_renderer);

    // OLD / NEW / SPLIT art. Geometry, collision, actors and lighting are shared; only the art differs.
    const ArtKit& kit = ArtKit::get();
    const ArtCompare& compare = ArtCompare::get();
    const ArtCompare::Mode artMode = kit.available() ? compare.mode() : ArtCompare::Mode::OLD;
    const ArtKit::View kitView = artView((float)camX, (float)camY);
    auto eachArt = [&](auto&& draw){
        if(artMode != ArtCompare::Mode::SPLIT){ draw(artMode == ArtCompare::Mode::NEW); return; }
        const int split = (int)compare.splitX();
        const SDL_Rect left{0, 0, split, 720}, right{split, 0, 1600 - split, 720};
        SDL_SetRenderClipRect(renderer, &left);  draw(false);
        SDL_SetRenderClipRect(renderer, &right); draw(true);
        SDL_SetRenderClipRect(renderer, nullptr);
    };

    eachArt([&](bool isNew){
        if(isNew) kit.draw(renderer, ArtKit::Pass::BACK, kitView);
        else m_backgroundBuilder.render(m_renderer);
    });
    m_ambientParticles.renderBack(m_renderer);
    m_ambience.renderBack(m_renderer);

    // camera culling: one view for the whole world pass (same rounded camera the draws below subtract)
    const Cull::View view = Cull::world();
    const float tilePx = TILE_SIZE * SCALE;

    eachArt([&](bool isNew){
        SDL_Texture* tileset = isNew ? kit.terrain() : m_tileset;
        for(const auto& tile : (isNew ? m_newWallTiles : m_wallTiles))
        {
            if(!Cull::hit(view, tile.x, tile.y, tilePx, tilePx)) continue;
            SDL_FRect dst = {
                    tile.x - (float)camX,
                    tile.y - (float)camY,
                    TILE_SIZE * SCALE, TILE_SIZE * SCALE};

            if (tile.flip) {
                SDL_RenderTextureRotated(renderer, tileset, &tile.src, &dst, 0.0f, nullptr, SDL_FLIP_HORIZONTAL_AND_VERTICAL);
            } else {
                SDL_RenderTexture(renderer, tileset, &tile.src, &dst);
            }
        }

        for(auto const& tile:m_wallShape.tiles){
            if(!Cull::hit(view, tile.x, tile.y, tile.w, tile.h)) continue;
            SDL_FRect src = tile.src;
            SDL_FRect dst{tile.x-(float)camX,tile.y-(float)camY,tile.w,tile.h};
            SDL_RenderTexture(renderer,tileset,&src,&dst);
        }

        if(isNew) kit.draw(renderer, ArtKit::Pass::FLOOR, kitView);   // painted floor over the ground tiles

        for(const auto& platform : m_platforms){
            int tileSize =TILE_SIZE;

            const int platformWidth = (int)platform.w;
            const int platformHeight = (int)platform.h;

            int widthTiles = platformWidth / tileSize;
            int heightTiles = platformHeight / tileSize;

            // camera culling: skip the platform, then walk only the tile columns / rows that touch the screen.
            // (left / right / top / bottom below still use the REAL tile index, so the edge art is unchanged)
            if(widthTiles <= 0 || heightTiles <= 0) continue;
            // decorations reach past the collision box, so cull with a margin
            if(!Cull::hit(view, platform.x - 160.0f, platform.y - 200.0f, widthTiles * tilePx + 320.0f, heightTiles * tilePx + 400.0f)) continue;
            if(isNew && heightTiles == 1){
                const int pieceType = platform.platformType == SpriteType::WOODEN_PLATFORM ? 0
                                                                                           : platform.platformType == SpriteType::STONE_PLATFORM  ? 1
                                                                                                                                                  : platform.platformType == SpriteType::GOLD_PLATFORM   ? 2 : -1;
                if(ArtKit::get().drawPlatform(renderer, pieceType, platformWidth, platform.x - camX, platform.y - camY)) continue;
            }
            if(!Cull::hit(view, platform.x, platform.y, widthTiles * tilePx, heightTiles * tilePx)) continue;
            const int firstX = std::clamp((int)std::floor((view.x - platform.x) / tilePx), 0, widthTiles - 1);
            const int lastX  = std::clamp((int)std::floor((view.x + view.w - platform.x) / tilePx), 0, widthTiles - 1);
            const int firstY = std::clamp((int)std::floor((view.y - platform.y) / tilePx), 0, heightTiles - 1);
            const int lastY  = std::clamp((int)std::floor((view.y + view.h - platform.y) / tilePx), 0, heightTiles - 1);

            for (int y = firstY; y <= lastY; y++) {
                for (int x = firstX; x <= lastX; x++) {

                    SDL_FRect src;

                    bool left = (x == 0);
                    bool right = (x == widthTiles - 1);
                    bool top = (y == 0);
                    bool bottom = (y == heightTiles - 1);

                    if(heightTiles ==1){

                        if(platform.platformType == SpriteType::GOLD_PLATFORM){

                            if (left) src = {SpriteCollection::goldPlatform.x, 0.00f, TILE_SIZE, TILE_SIZE};

                            else if (right)
                                src = {SpriteCollection::goldPlatform.x + 32.00f, 0.00f, TILE_SIZE,
                                       TILE_SIZE};

                            else
                                src = {SpriteCollection::goldPlatform.x + TILE_SIZE, 0.00f, TILE_SIZE,
                                       TILE_SIZE};
                        }

                        else if(platform.platformType == SpriteType::WOODEN_PLATFORM){
                            if (left) src = {SpriteCollection::woodenPlatform.x,
                                             SpriteCollection::woodenPlatform.y, TILE_SIZE, TILE_SIZE};

                            else if (right)
                                src = {SpriteCollection::woodenPlatform.x + 32.00f,
                                       SpriteCollection::woodenPlatform.y, TILE_SIZE,TILE_SIZE};

                            else
                                src = {SpriteCollection::woodenPlatform.x + TILE_SIZE,
                                       SpriteCollection::woodenPlatform.y, TILE_SIZE,
                                       TILE_SIZE};

                        }

                        else if(platform.platformType == SpriteType::STONE_PLATFORM) {
                            if (left) src = {SpriteCollection::stonePlatform.x,
                                             SpriteCollection::stonePlatform.y, TILE_SIZE, TILE_SIZE};

                            else if (right)
                                src = {SpriteCollection::stonePlatform.x + 32.00f,
                                       SpriteCollection::stonePlatform.y, TILE_SIZE,TILE_SIZE};

                            else
                                src = {SpriteCollection::stonePlatform.x + TILE_SIZE,
                                       SpriteCollection::stonePlatform.y, TILE_SIZE,
                                       TILE_SIZE};
                        }

                    }

                    SDL_FRect dst = {(platform.x+x* (TILE_SIZE * SCALE)) - camX,
                                     ( platform.y+y * (TILE_SIZE * SCALE)) - camY,
                                     TILE_SIZE * SCALE, TILE_SIZE * SCALE};

                    SDL_RenderTexture(renderer, tileset, &src, &dst);
                }

            }

        }
    });
    // boss levels: the exit flag only exists once the boss is dead
    if(!m_bossBuilder.hasLivingBoss() &&
       Cull::hit(view, m_checkPoint.x, m_checkPoint.y, m_checkPoint.w, m_checkPoint.h)){   // camera culling
        SDL_FRect checkPointDst{m_checkPoint.x-camX,m_checkPoint.y-camY,m_checkPoint.w,m_checkPoint.h};
        if(m_checkPoint.aniType == CheckPointAni::NO_FLAG)
        {
            SDL_FRect checkPointSrc{0.00f,0.00f,64.00f,64.00f};
            SDL_RenderTexture(renderer,Engine::Get().getAssetManager().getTexture(TextureType::CHECKPOINT_FLAG_NO),
                              &checkPointSrc,&checkPointDst);
        }
        if(m_checkPoint.aniType == CheckPointAni::FLAG_OUT)
        {
            SDL_FRect checkPointSrc{0.00f+64.00f*m_checkPoint.currentFrame,0.00f,64.00f,64.00f};
            SDL_RenderTexture(renderer,Engine::Get().getAssetManager().getTexture(TextureType::CHECKPOINT_FLAG_OUT),
                              &checkPointSrc,&checkPointDst);
        }
        if(m_checkPoint.aniType == CheckPointAni::FLAG_IDLE)
        {
            SDL_FRect checkPointSrc{0.00f+64.00f*m_checkPoint.currentFrame,0.00f,64.00f,64.00f};
            SDL_RenderTexture(renderer,Engine::Get().getAssetManager().getTexture(TextureType::CHECKPOINT_FLAG_IDLE),
                              &checkPointSrc,&checkPointDst);
        }

    }

    m_decorBuilder.render(m_renderer);
    m_particleSystem.render(m_renderer);
    m_trapBuilder.render(m_renderer);
    m_fruitBuilder.render(m_renderer);
    if(m_isDoubleJumping){

        SDL_FRect doubleJumpDst{
                m_player.x + m_player.spriteOffsetX - (float)camX,
                m_player.y + m_player.spriteOffsetY - (float)camY,
                m_player.spriteW, m_player.spriteH};
        SDL_FRect doubleJumpSrc{
                static_cast<float>(0 + (m_doubleJumpFrame * DOUBLE_JUMP_FRAME_W)), 0,
                (float)DOUBLE_JUMP_FRAME_W, (float)DOUBLE_JUMP_FRAME_H};
        if(!m_isPlayerfacingRight){
            SDL_RenderTextureRotated(renderer, Engine::Get().getAssetManager().getTexture(
                                             TextureType::PLAYER_DOUBLE_JUMP), &doubleJumpSrc, &doubleJumpDst, 0.0f, nullptr,
                                     SDL_FLIP_HORIZONTAL);
        } else {
            SDL_RenderTexture(renderer, Engine::Get().getAssetManager().getTexture(
                    TextureType::PLAYER_DOUBLE_JUMP), &doubleJumpSrc, &doubleJumpDst);
        }
    }
    Engine::Get().getPostProcessor().endBloomGroup(m_renderer);
    m_enemyBuilder.render(m_renderer);
    m_bossBuilder.render(m_renderer);
    renderArenaGates(m_renderer);
    renderSecretDoors(m_renderer);
    m_interactableBuilder.renderWorld(m_renderer);

    SDL_FRect dst = {m_player.x+m_player.spriteOffsetX-(float)camX,
                     m_player.y+m_player.spriteOffsetY-(float)camY,
                     m_player.spriteW,m_player.spriteH};

    SDL_FRect src = {(float) (0 + (SPRITE_WIDTH * m_currentFrame)), 0, SPRITE_WIDTH, SPRITE_HEIGHT};
    if(m_isDead){
        // white silhouette flash, then the hurt pose tumbling away (rotation starts when the pop does)
        int deathFrame = (m_deathTimer < PLAYER_DEATH_WHITE_S) ? PLAYER_DEATH_FRAME_WHITE : PLAYER_DEATH_FRAME_POSE;
        src.x = (float)(SPRITE_WIDTH * deathFrame);
        double angle = (m_deathTimer > PLAYER_DEATH_FREEZE_S)
                       ? m_deathDir * PLAYER_DEATH_SPIN_DEG_S * (m_deathTimer - PLAYER_DEATH_FREEZE_S) : 0.0;
        SDL_SetTextureAlphaMod(m_playerTexture, 255);
        SDL_RenderTextureRotated(renderer, m_playerTexture, &src, &dst, angle, nullptr,
                                 m_isPlayerfacingRight ? SDL_FLIP_NONE : SDL_FLIP_HORIZONTAL);
    }
    else {
        if(PlayerDetail::getInstance().isInvincible())
            SDL_SetTextureAlphaMod(m_playerTexture, isBlinkFrame() ? 80 : 150);
        else
            SDL_SetTextureAlphaMod(m_playerTexture,255);

        if(!m_isPlayerfacingRight)
        {
            SDL_RenderTextureRotated(renderer, m_playerTexture, &src, &dst, 0.0f, nullptr,
                                     SDL_FLIP_HORIZONTAL);
        }
        else
        {
            SDL_RenderTexture(renderer, m_playerTexture, &src, &dst);
        }
        if(FrameClock::now() < m_playerFlashEnd){
            // damage flash: second additive pass pushes the sprite toward white
            SDL_SetTextureBlendMode(m_playerTexture, SDL_BLENDMODE_ADD);
            SDL_SetTextureAlphaMod(m_playerTexture, 230);
            SDL_RenderTextureRotated(renderer, m_playerTexture, &src, &dst, 0.0f, nullptr,
                                     m_isPlayerfacingRight ? SDL_FLIP_NONE : SDL_FLIP_HORIZONTAL);
            SDL_SetTextureAlphaMod(m_playerTexture, 255);
            SDL_SetTextureBlendMode(m_playerTexture, SDL_BLENDMODE_BLEND);
        }
    }
    //player name rendering (hidden while dead - it would hover in place while the body tumbles)
    SDL_FRect playerNameDst{m_player.x+m_player.spriteOffsetX-(float)camX+(12.50f*P_scale)
                            -(50+1*static_cast<float>(PlayerDetail::getInstance().getPlayerName().length()))/2,
                            m_player.y+m_player.spriteOffsetY-(float)camY-(2.00f*P_scale) -10,
                            50+1*static_cast<float>(PlayerDetail::getInstance().getPlayerName().length()),
                            45.00f};
    if(!m_isDead) SDL_RenderTexture(renderer,m_playerNameTextue, nullptr,&playerNameDst);


    eachArt([&](bool isNew){
        m_blockBuilder.render(m_renderer, isNew ? kit.terrain() : m_tileset);
    });

    // Group 2: foreground only, drawn after the player/blocks so it composites on top of them.
    Engine::Get().getPostProcessor().beginBloomGroup(m_renderer);
    if(m_isAttacking)
    {
        SDL_Texture* slashTex = Engine::Get().getAssetManager().getTexture(TextureType::ATTACK_PLAYER_SLASH);
        SDL_FRect slashSrc{static_cast<float>(0 + (m_tempInc * 48)), 0, 48, 24};
        if(m_slashDir == SlashDir::SIDE){
            const float rangeMul = PlayerDetail::getInstance().slashRangeMul();
            SDL_FRect slashDst{m_player.x - 40 - camX, m_player.y - 20 - camY, 48 * P_scale * rangeMul,
                               24 * P_scale};
            if (!m_isPlayerfacingRight) {
                // mirrored arc: keep its right edge (next to the player) where it was, stretch to the left
                slashDst.x = (slashDst.x - 120) + (48 * P_scale) - slashDst.w;
                SDL_RenderTextureRotated(renderer, slashTex, &slashSrc, &slashDst, 0.0f, nullptr,
                                         SDL_FLIP_HORIZONTAL);
            } else {
                SDL_RenderTexture(renderer, slashTex, &slashSrc, &slashDst);
            }
        } else {
            // up / down: the same sheet turned 90 degrees. The side sprite's centre sits 60px out from the
            // player's centre along the swing, so the turned one is centred 60px above / below it.
            const bool up = (m_slashDir == SlashDir::UP);
            const float pcx = m_player.x + m_player.w * 0.5f - camX;
            const float pcy = m_player.y + m_player.h * 0.5f - camY;
            const float rangeMul = PlayerDetail::getInstance().slashRangeMul();
            const float artW = 48 * P_scale * rangeMul;                   // the sprite's length, along the swing
            const float along = -60.0f + artW * 0.5f;                     // its inner end stays 60px behind the centre
            const float cx = pcx;
            const float cy = pcy + (up ? -along : along);
            SDL_FRect slashDst{cx - artW * 0.5f, cy - 12 * P_scale, artW, 24 * P_scale};
            // facing right: the sprite points right -> turn it CCW to point up / CW to point down.
            // facing left: mirror it first, then turn the other way so the arc keeps the facing side's handedness.
            double angle = up ? -90.0 : 90.0;
            SDL_FlipMode flip = SDL_FLIP_NONE;
            if(!m_isPlayerfacingRight){
                angle = -angle;
                flip = SDL_FLIP_HORIZONTAL;
            }
            SDL_RenderTextureRotated(renderer, slashTex, &slashSrc, &slashDst, angle, nullptr, flip);
        }
    }

    if(m_isBeaming && m_beamHitBox.w > 0.0f){
        constexpr float BEAM_SRC_CAP_W = 37.0f;
        constexpr float BEAM_SRC_MID_W = 119.0f;
        constexpr float BEAM_SRC_H     = 40.0f;

        SDL_Texture* beamTexture = Engine::Get().getAssetManager().getTexture(TextureType::ATTACK_PLAYER_BEAM);
        SDL_FlipMode beamFlip = m_isPlayerfacingRight ? SDL_FLIP_NONE : SDL_FLIP_HORIZONTAL;

        float scaleY = m_beamHitBox.h / BEAM_SRC_H;
        float capW = BEAM_SRC_CAP_W * scaleY;
        if(capW * 2.0f > m_beamHitBox.w) capW = m_beamHitBox.w * 0.5f; // beam too short for both caps at full size - shrink them to meet in the middle, skip the mid segment
        float midW = m_beamHitBox.w - capW * 2.0f;

        float beamScreenX = m_beamHitBox.x - camX;
        float beamScreenY = m_beamHitBox.y - camY;

        // "near" cap sits at the player's edge (the origin of the beam), "far" cap is the tip,
        // and the stretched middle segment fills the gap between them.
        float nearCapX, farCapX, midX;
        if(m_isPlayerfacingRight){
            nearCapX = beamScreenX;
            midX     = beamScreenX + capW;
            farCapX  = beamScreenX + m_beamHitBox.w - capW;
        } else {
            farCapX  = beamScreenX;
            midX     = beamScreenX + capW;
            nearCapX = beamScreenX + m_beamHitBox.w - capW;
        }

        SDL_FRect nearCapSrc{0.0f, 0.0f, BEAM_SRC_CAP_W, BEAM_SRC_H};
        SDL_FRect nearCapDst{nearCapX, beamScreenY, capW, m_beamHitBox.h};
        SDL_RenderTextureRotated(renderer, beamTexture, &nearCapSrc, &nearCapDst, 0.0f, nullptr, beamFlip);

        if(midW > 0.0f){
            SDL_FRect midSrc{BEAM_SRC_CAP_W, 0.0f, BEAM_SRC_MID_W, BEAM_SRC_H};
            SDL_FRect midDst{midX, beamScreenY, midW, m_beamHitBox.h};
            SDL_RenderTextureRotated(renderer, beamTexture, &midSrc, &midDst, 0.0f, nullptr, beamFlip);
        }

        SDL_FRect farCapSrc{BEAM_SRC_CAP_W + BEAM_SRC_MID_W, 0.0f, BEAM_SRC_CAP_W, BEAM_SRC_H};
        SDL_FRect farCapDst{farCapX, beamScreenY, capW, m_beamHitBox.h};
        SDL_RenderTextureRotated(renderer, beamTexture, &farCapSrc, &farCapDst, 0.0f, nullptr, beamFlip);
    }


    m_fxParticles.render(m_renderer);   // hit sparks / flashes (additive, glow via this bloom group)

    eachArt([&](bool isNew){
        if(isNew) kit.draw(renderer, ArtKit::Pass::FRONT, kitView);
        else m_foregroundBuilder.render(m_renderer);
    });
    m_ambientParticles.renderFront(m_renderer);
    m_ambience.renderFront(m_renderer);
    Engine::Get().getPostProcessor().endBloomGroup(m_renderer);

    // ambient darkness + player light + light objects, all described by the level file (D / L lines)
    m_lighting.render(m_renderer, (float)camX, (float)camY,
                      m_player.x + m_player.spriteOffsetX + m_player.spriteW * 0.5f - (float) camX,
                      m_player.y + m_player.spriteOffsetY + m_player.spriteH * 0.5f - (float) camY);
    m_ambience.renderOverlay(m_renderer);   // lens flare, lightning flash, weather tint (after the darkness pass)
    m_parryFx.render(m_renderer, (float)camX, (float)camY);   // parry flash: its own light (not dimmed by caves / tinted by weather), but still hidden by an unentered room
    m_rooms.render(m_renderer, (float)camX, (float)camY);   // rooms the player has not entered yet stay black (caves / buildings)

    renderComboCounter(renderer);   // after the light/vignette so it isn't darkened
    m_interactableBuilder.renderDialog(renderer);   // screen-space dialog box, on top of the world
    m_bossBuilder.renderHud(renderer);              // boss health bar (screen space)
    renderBossName(renderer);

    updateHurtAudio();              // wall-clock based: the audio also recovers while the pause menu is up
    if(m_hurtVignette > 0.0f){
        // red frame, clear middle: outer rectangle red, inner rectangle transparent, vertex colours blend between
        const float t = std::min(1.0f, m_hurtVignette / 0.9f);
        const float a = t * t * 0.6f;
        const float W = Camera::getInstance().getCamera().w, H = Camera::getInstance().getCamera().h;
        const float ix = W * 0.22f, iy = H * 0.22f;
        const SDL_FColor edge{0.85f, 0.04f, 0.04f, a}, clear{0.85f, 0.04f, 0.04f, 0.0f};
        SDL_Vertex v[8] = {
                {{0,0},edge,{0,0}}, {{W,0},edge,{0,0}}, {{W,H},edge,{0,0}}, {{0,H},edge,{0,0}},
                {{ix,iy},clear,{0,0}}, {{W-ix,iy},clear,{0,0}}, {{W-ix,H-iy},clear,{0,0}}, {{ix,H-iy},clear,{0,0}}
        };
        int idx[24];
        for(int i = 0; i < 4; i++){
            const int n = (i + 1) % 4;
            idx[i*6+0] = i;     idx[i*6+1] = n;     idx[i*6+2] = 4 + n;
            idx[i*6+3] = i;     idx[i*6+4] = 4 + n; idx[i*6+5] = 4 + i;
        }
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_RenderGeometry(renderer, nullptr, v, 8, idx, 24);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    }
    if(m_impactFlash > 0.0f){
        // impact frame: near-solid white on the first frames, fading out fast
        const float a = std::min(1.0f, m_impactFlash / 0.10f);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, (Uint8)(a * a * 235.0f));
        SDL_FRect full{0.0f, 0.0f, Camera::getInstance().getCamera().w, Camera::getInstance().getCamera().h};
        SDL_RenderFillRect(renderer, &full);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    }
    ArtCompare::get().drawOverlay(renderer, kit.name(), kit.available());
}

ArtKit::View GameState::artView(float camX, float camY) const {
    const SDL_FRect& world = m_wallCollisionRect;
    const float tile = TILE_SIZE * SCALE;
    ArtKit::View v{};
    v.camX = camX;
    v.camY = camY;
    v.centerCamX = world.x + (world.w - 1600.0f) * 0.5f;
    v.lowestCamY = std::max(world.y, world.y + world.h + tile - 720.0f);   // same clamp as the follow camera
    v.floorY = !m_grounds.empty() ? m_grounds.front().y
                                  : world.y + std::ceil(world.h / tile) * tile - tile;   // bottom row of the room border
    v.alternate = m_level == 22 || (m_level == 18 && !m_bosses.empty() && m_bosses[0].phase == BossPhase::PHASE_2);
    v.climbs = m_level == 23;
    return v;
}

// Footstep surface of the level (Z ... STEPS=, else snow / rain / leaves / grass / concrete from the weather + biome)
static SoundType footstepSoundFor(StepSurface surface){
    switch(surface){
        case StepSurface::GRASS:  return SoundType::SFX_FOOTSTEP_GRASS;
        case StepSurface::LEAVES: return SoundType::SFX_FOOTSTEP_LEAVES;
        case StepSurface::SNOW:   return SoundType::SFX_FOOTSTEP_SNOW;
        default:                  return SoundType::SFX_FOOTSTEPS;
    }
}

// How loud each environment sound is before the SFX slider (tune them here)
static constexpr float AMB_GAIN_RAIN      = 0.55f;
static constexpr float AMB_GAIN_WIND      = 0.60f;
static constexpr float AMB_GAIN_THUNDER   = 0.90f;
static constexpr float AMB_GAIN_GUST      = 0.70f;

// ambience simulation + everything the environment sounds like:
//   loops   rain (rain_light_loop) and wind follow the weather
//   shots   thunder on each lightning strike (panned to where the bolt was), a gust whoosh when a gust starts
void GameState::updateAmbience(float dt){
    m_ambience.update(dt);
    m_rooms.update(dt, m_player.x + m_player.w * 0.5f, m_player.y + m_player.h * 0.5f);
    AssetManager& assets = Engine::Get().getAssetManager();
    const float scale = m_ambience.soundScale();

    float strength = 0.0f, pan = 0.0f;
    if(m_ambience.consumeThunder(strength, pan)){
        Camera::getInstance().addTrauma(0.10f + 0.20f * strength);   // low rumble
        assets.playSoundAt(0.0f, 0.0f, pan * 450.0f, -150.0f, SoundType::SFX_THUNDER, (0.55f + 0.45f * strength) * AMB_GAIN_THUNDER * scale);
    }
    float gustStrength = 0.0f, gustDir = 1.0f;
    if(m_ambience.consumeGust(gustStrength, gustDir)){
        assets.playSoundAt(0.0f, 0.0f, gustDir * 500.0f, 0.0f, SoundType::SFX_WIND_GUST, (0.35f + 0.65f * gustStrength) * AMB_GAIN_GUST * scale);
    }

    // glide every bed to its target (about half a second), so weather swells in and out instead of popping
    const AmbienceFx::SoundLevels lv = m_ambience.soundLevels();
    const float target[2] = { lv.rain * AMB_GAIN_RAIN, lv.wind * AMB_GAIN_WIND };
    const float rate[2]   = { 1.6f, 2.2f };
    const AmbientLoop loop[2] = { AmbientLoop::RAIN, AmbientLoop::WIND };
    for(int i = 0; i < 2; ++i){
        m_ambientGain[i] += (target[i] - m_ambientGain[i]) * std::min(1.0f, dt * rate[i]);
        if(target[i] <= 0.0f && m_ambientGain[i] < 0.01f) m_ambientGain[i] = 0.0f;   // finish the fade-out, then the stream stops
        assets.setAmbientLoop(loop[i], m_ambientGain[i]);
    }
}

void GameState::update(float dt){

    if(PlayerDetail::getInstance().getPlayerHP() <= 0 && !m_isDead){
        startPlayerDeath();
    }
    if(m_isDead){
        if(m_exactFreeze) endExactFreeze();
        updateDeath(dt);
        return;     // no input, collisions, hits or camera follow while the death animation plays
    }
    // hit-stop: freeze the simulation for a few ms on impact. Shake + sparks keep running on real dt,
    // and the wall-clock (SDL_GetTicks) timers are pushed forward so the freeze doesn't eat them.
    if(m_hitStop > 0.0f){
        m_hitStop -= dt;
        if(m_exactFreeze){
            // PARRY FREEZE-FRAME: nothing moves. No particles, no weather, no camera shake, no spark animation, and the
            // render clock (utils/FrameClock.h) is stopped too, so flashes / pulses / light flicker hold the clash pose.
            // Ends on WALL-CLOCK time, so a slow frame can never stretch the freeze past its length.
            InputDispatcher::getInstance().consumeAttack();     // slashes mashed during the freeze are dropped: the next strike needs a fresh, timed slash
            updateHurtAudio();                                   // audio only
            if(SDL_GetTicks() - FrameClock::frozenAt() >= m_exactFreezeMs){
                m_hitStop = 0.0f;
                endExactFreeze();
                if(m_endSlashAfterFreeze){
                    // a deflected strike of a combo: the swing ends with the freeze, so the NEXT strike can be parried with a fresh slash
                    m_endSlashAfterFreeze = false;
                    m_isAttacking = false;
                    m_tempInc = 0;
                }
            }
            return;
        }
        const unsigned int frozenMs = (unsigned int)(dt * 1000.0f + 0.5f);
        m_aniLastTime = SDL_GetTicks();                 // pauses the player/slash frame animation
        m_enemyBuilder.shiftTimers(frozenMs);
        m_bossBuilder.shiftTimers(frozenMs);
        if(m_hurtAnimEndTime)  m_hurtAnimEndTime  += frozenMs;
        if(m_knockbackEndTime) m_knockbackEndTime += frozenMs;
        if(m_recoilEndTime)    m_recoilEndTime    += frozenMs;   // the parry shove must survive its own 100ms freeze
        if(m_playerFlashEnd)   m_playerFlashEnd   += frozenMs;
        m_fxParticles.update(dt);
        if(m_hitStop <= 0.0f && m_endSlashAfterFreeze){
            // a deflected strike of a combo: the swing ends with the freeze, so the NEXT strike can be parried with a fresh slash
            m_endSlashAfterFreeze = false;
            m_isAttacking = false;
            m_tempInc = 0;
        }
        // weather is not gameplay: rain, snow, the aurora, the wind/rain beds and the room-darkness fade keep moving on
        // real time, so a (frequent) parry freeze never makes the ambience stutter.
        m_ambientParticles.update(dt);
        updateAmbience(dt);
        updateRealtimeFx(dt);
        return;
    }

    // slow motion (after the freeze): scale the simulation dt, and push the wall-clock (SDL_GetTicks) timers
    // forward by the time we "didn't" simulate so animations / cooldowns / enemy AI slow down with it.
    const float realDt = dt;
    if(m_slowMoLeft > 0.0f){
        m_slowMoLeft -= realDt;
        const float t = std::min(1.0f, std::max(0.0f, 1.0f - m_slowMoLeft / m_slowMoTotal));
        const float e = t * t * (3.0f - 2.0f * t);                         // smoothstep back to normal speed
        m_timeScale = m_slowMoMin + (1.0f - m_slowMoMin) * e;
    } else {
        m_timeScale = 1.0f;
    }
    if(m_timeScale < 0.999f){
        dt *= m_timeScale;
        m_timeDebtMs += (1.0f - m_timeScale) * realDt * 1000.0f;
        const unsigned int ms = (unsigned int)m_timeDebtMs;
        m_timeDebtMs -= (float)ms;
        if(ms > 0){
            m_aniLastTime = std::min<uint32_t>(m_aniLastTime + ms, SDL_GetTicks());
            m_enemyBuilder.shiftTimers(ms);
            m_bossBuilder.shiftTimers(ms);
            if(m_hurtAnimEndTime)  m_hurtAnimEndTime  += ms;
            if(m_knockbackEndTime) m_knockbackEndTime += ms;
            if(m_recoilEndTime)    m_recoilEndTime    += ms;
        }
    }

    // (no magic regeneration any more: magic is only gained by landing slashes, see awardHitMagic)
    m_fruitBuilder.update(dt);
    m_decorBuilder.update(dt);

    // interactables: open/advance dialogs, and hold the player still while one is open
    if(m_interactableBuilder.isChoicePending()){      // ACCEPT / DENY: left / right picks (interact confirms below)
        const InputDispatcher& in = InputDispatcher::getInstance();
        m_interactableBuilder.selectChoice(in.movingLeft ? -1 : (in.movingRight ? 1 : 0));
    }
    // Pisuke stays caged while any enemy stands within his guard radius
    for(const Interactable& qi : m_interactableBuilder.getInteractables()){
        if(!qi.isPisuke) continue;
        const float pcx = qi.x + qi.w * 0.5f, pcy = qi.y + qi.h * 0.5f;
        bool guarded = false;
        for(const Enemy& en : m_enemyBuilder.getEnemies()){
            if(en.isDead) continue;                  // defeated enemies stay in the list, flagged dead
            const float dx = (en.x + en.w * 0.5f) - pcx, dy = (en.y + en.h * 0.5f) - pcy;
            if(dx * dx + dy * dy < qi.guardRadius * qi.guardRadius){ guarded = true; break; }
        }
        m_interactableBuilder.setPisukeGuarded(guarded);
        break;
    }
    if(InputDispatcher::getInstance().consumeInteract()) m_interactableBuilder.interact();
    if(m_interactableBuilder.consumeShopRequest()){ openShop(); return; }   // the merchant: shop screen, game paused under it
    m_interactableBuilder.update(dt, SDL_FRect{m_player.x, m_player.y, m_player.w, m_player.h});
    if(m_interactableBuilder.isDialogOpen()) InputDispatcher::getInstance().inputLogClear();

    m_previousY =m_player.y;

    handlePhysicAndInput(dt);

    if(m_isAttacking){
        // slash range upgrade: the reach grows / shrinks from the player outward (the near edge never moves)
        const float rangeMul = PlayerDetail::getInstance().slashRangeMul();
        if(m_slashDir == SlashDir::SIDE){
            const float baseW = 29 * P_scale;
            const float w = baseW * rangeMul;
            m_playerHitBox = {m_player.x+40,m_player.y +15,w,15 * P_scale};
            if (!m_isPlayerfacingRight) {
                const float nearEdge = (m_player.x + 40 - 185) + baseW;    // where the left-facing box meets the player
                m_playerHitBox.x = nearEdge - w;
            }
        } else {
            // up / down: a box centred on the player, 145px long x range (same as the side swing) and 130px wide
            const float pcx = m_player.x + m_player.w * 0.5f;
            const float pcy = m_player.y + m_player.h * 0.5f;
            m_playerHitBox.w = 130.0f;
            m_playerHitBox.h = 145.0f * rangeMul;
            m_playerHitBox.x = pcx - 65.0f;
            m_playerHitBox.y = (m_slashDir == SlashDir::UP) ? (pcy - 20.0f - m_playerHitBox.h) : (pcy + 20.0f);
        }
    }
    else {
        m_playerHitBox ={0.00f};
    }

    m_isGrounded=false;

    const float xBeforeCollision = m_player.x;
    const float speedBeforeCollision = std::fabs(m_velocityX);
    handleCollision();
    {
        // slammed into a wall/block at speed: dust puff + small shake, once per impact
        const float push = xBeforeCollision - m_player.x;      // >0 = shoved left (wall on the right)
        if(m_isDashing && std::fabs(push) > 1.0f) endDash();   // ran into a wall: the lunge is over
        if(std::fabs(push) > 1.0f){
            if(!m_wallBump && speedBeforeCollision >= 350.0f){
                m_wallBump = true;
                const float contactX = push > 0.0f ? m_player.x + m_player.w : m_player.x;
                m_particleSystem.emitBurst(contactX, m_player.y + m_player.h * 0.7f, 5, 80.0f, 220.0f,
                                           0.25f, 0.40f, 40.0f, 220, 220, 220);
                Camera::getInstance().addTrauma(0.08f);
            }
        } else {
            m_wallBump = false;
        }
    }

    for(int i =0;i<m_traps.size();i++)
    {
        //fire
        if(m_traps[i].type == TrapType::FIRE)
            m_trapBuilder.checkFireCollision(i,m_player.x,m_player.y,m_player.w,m_player.h);
        if(m_trapBuilder.isSolid(i)){
            gameMath::collisionSide side =m_trapBuilder.resolveTrapCollision(i, m_player.x, m_player.y,
                                                                             m_player.w, m_player.h,
                                                                             m_previousY,m_velocityY);


            if(side != gameMath::collisionSide::NONE&&(m_trapBuilder.trapHasPath(m_traps[i].type)||m_traps[i].type==TrapType::FALLING_PLATFORM)){
                SDL_FPoint trapDelta =m_trapBuilder.getTrapDelta(i);
                m_player.x+=trapDelta.x;
                if(m_traps[i].colliderType != ColliderType::ONE_WAY && side ==gameMath::collisionSide::TOP)
                    m_player.y+=trapDelta.y;
            }
            switch (side) {
                case gameMath::collisionSide::TOP:
                    if(m_traps[i].type == TrapType::FALLING_PLATFORM) {
                        m_trapBuilder.triggerFall(i);
                    }
                    m_isGrounded =true;
                    m_velocityY =0.0f;
                    break;
                case gameMath::collisionSide::BOTTOM:
                    m_velocityY =0.0f;
                case gameMath::collisionSide::LEFT:
                case gameMath::collisionSide::RIGHT:
                case gameMath::collisionSide::NONE:
                    break;
            }
        }
        //trampoline
        bool trampolineJump =false;
        if(m_traps[i].type == TrapType::TRAMPOLINE)
            trampolineJump=m_trapBuilder.checkTrampolineBounce(i,m_player.x,m_player.y,m_player.w,m_player.h,m_particleSystem);
        if(trampolineJump){
            // throw the player the way the trampoline faces (UP = the original behaviour)
            const SDL_FPoint launch = m_trapBuilder.getLaunchDir(i);
            m_velocityY=0.0f;
            m_isGrounded = false;
            if(launch.x != 0.0f){
                // wall trampoline: shoved sideways with a little lift; held like a recoil so the
                // "no input -> velocityX = 0" reset doesn't eat the launch right away
                const uint32_t launchNow = SDL_GetTicks();
                m_velocityX = launch.x * TRAMPOLINE_SIDE_SPEED;
                m_velocityY = -TRAMPOLINE_SIDE_LIFT;
                m_recoilEndTime = launchNow + TRAMPOLINE_SIDE_MS;
                m_knockbackEndTime = launchNow + TRAMPOLINE_SIDE_MS;
                m_isPlayerfacingRight = launch.x > 0.0f;
            } else {
                m_velocityY += 1500.0f * launch.y;   // up: -1500 (as before), ceiling trampoline: pushes down
            }
            m_jumpCutEligible = false;
            m_jumpsUsed = 1; // counts as the first jump - one air jump still available after
        }

    }

    m_trapBuilder.updatePath(dt);
    SDL_FRect playerRect{m_player.x,m_player.y,m_player.w,m_player.h};
    m_enemyBuilder.update(dt,playerRect,m_wallCollisionRect,m_grounds,m_platforms,m_blocks);
    flushEnemyDeathEffects();
    PlayerDetail::getInstance().addScore(m_enemyBuilder.consumeReflectKills() * ENEMY_KILL_SCORE);   // killed by a reflected projectile
    {
        BossPlayerInfo info;
        info.slashStarted = (m_attackId != m_bossPrevAttackId);   // a new swing began (parry timing)
        info.attacking = m_isAttacking;
        info.grounded = m_isGrounded;
        m_bossPrevAttackId = m_attackId;
        m_bossBuilder.setPlayerInfo(info);
    }
    m_bossBuilder.update(dt,playerRect,m_wallCollisionRect,m_grounds,m_platforms,m_blocks);
    flushBossEffects();
    {   // held by a boss (rat bite / brontos head): the player is carried in its mouth until he breaks free
        SDL_FPoint grab;
        if(m_bossBuilder.isPlayerGrabbed(grab)){
            m_player.x = grab.x; m_player.y = grab.y;
            m_velocityX = 0.0f; m_velocityY = 0.0f;
        }
        // Ancient Sinner finisher: the player is pushed up and held in the air for the dash QTE
        float liftV = 0.0f;
        if(m_bossBuilder.getQteLift(SDL_FRect{m_player.x, m_player.y, m_player.w, m_player.h}, liftV)){
            m_velocityY = liftV;
            m_isGrounded = false;
        }
    }

    // player's weapons vs enemies: m_playerHitBox (melee) was just computed above,
    // m_beamHitBox (beam) was computed earlier this frame inside handlePhysicAndInput->tryBeam
    // the hit that would land now is combo hit #n; every COMBO_FINISHER_EVERY-th one shoves harder
    const uint32_t comboNow = SDL_GetTicks();
    const int comboIfHit = (comboNow - m_lastComboHit > COMBO_WINDOW_MS) ? 1 : m_combo + 1;
    const float knockMul = (comboIfHit % COMBO_FINISHER_EVERY == 0) ? 2.0f : 1.0f;

    int enemiesKilled = m_enemyBuilder.applyPlayerDamage(m_playerHitBox, m_isAttacking,
                                                         m_beamHitBox, m_isBeaming, dt, m_attackId, knockMul);
    if(enemiesKilled > 0){
        PlayerDetail::getInstance().addScore(enemiesKilled * ENEMY_KILL_SCORE);
    }
    const int bossesKilled = m_bossBuilder.applyPlayerDamage(m_playerHitBox, m_isAttacking,
                                                             m_beamHitBox, m_isBeaming, dt, m_attackId, knockMul);
    if(bossesKilled > 0){
        PlayerDetail::getInstance().addScore(m_bossBuilder.consumeKillScore());
    }
    // HIDDEN BOSS: slash the shopkeeper three times and he draws his blade
    {
        SDL_FRect merchantBody{0.0f, 0.0f, 0.0f, 0.0f};
        const InteractableBuilder::MerchantHit mh = m_interactableBuilder.hitMerchant(m_playerHitBox, m_isAttacking, m_attackId, merchantBody);
        if(mh != InteractableBuilder::MerchantHit::NONE){
            m_particleSystem.emitBurst(merchantBody.x + merchantBody.w * 0.5f, merchantBody.y + merchantBody.h * 0.45f,
                                       mh == InteractableBuilder::MerchantHit::ANGERED ? 26 : 10, 90.0f, 300.0f, 0.2f, 0.5f, 34.0f, 255, 220, 150);
            if(mh == InteractableBuilder::MerchantHit::ANGERED) angerMerchant(merchantBody);
        }
    }
    // magic: every slash that lands on an enemy or a boss pays a little (this is the ONLY way to gain magic)
    awardHitMagic(m_enemyBuilder.consumeSlashHits(), m_bossBuilder.consumeSlashHits());
    flushEnemyHitEffects();

    // Decorative props: any slash or the beam breaks them, a downward slash also pogos.
    {
        float hitX = 0.0f, hitY = 0.0f;
        int broke = 0;
        if(m_isBeaming) broke += m_decorBuilder.breakTouching(m_beamHitBox, hitX, hitY);
        const int slashed = m_isAttacking ? m_decorBuilder.breakTouching(m_playerHitBox, hitX, hitY) : 0;
        if(slashed > 0){
            m_wallHitId = m_attackId;       // the prop took the swing: no extra wall clink
            if(m_slashDir == SlashDir::DOWN && m_pogoId != m_attackId) startPogo();
            requestHitStop(0.03f);
        }
        if(broke + slashed > 0){
            m_fxParticles.emitObjectSpark(hitX, hitY, m_isPlayerfacingRight ? -1.0f : 1.0f);
            m_particleSystem.emitBurst(hitX, hitY, 10, 80.0f, 240.0f, 0.2f, 0.45f, 8.0f, 200, 190, 170);
            Camera::getInstance().addTrauma(0.08f);
            Engine::Get().getAssetManager().playSound(SoundType::SFX_ATTACK_SLASH_COLLISION);
        }
    }

    // Downward slash on a hazard trap / rock head = pogo. (Enemies pogo from onEnemyHit; walls, ground, platforms,
    // blocks and every other trap never bounce the player.) One bounce per swing.
    if(m_isAttacking && m_slashDir == SlashDir::DOWN && m_pogoId != m_attackId){
        float hitX = 0.0f, hitY = 0.0f;
        // hazard trap / rock head, or (Preacher phase 3) a sinner child with broken wings: both are pogo targets
        if(m_trapBuilder.checkPogoTarget(m_playerHitBox, hitX, hitY) ||
           m_bossBuilder.checkGhostPogo(m_playerHitBox, hitX, hitY)){
            startPogo();
            m_enemyHitId = m_attackId;       // counts as a landed hit: no extra wall clink for this swing
            const float facing = m_isPlayerfacingRight ? -1.0f : 1.0f;
            m_fxParticles.emitObjectSpark(hitX, hitY, facing);
            Camera::getInstance().addTrauma(0.10f);
            requestHitStop(0.04f);
            Engine::Get().getAssetManager().playSound(SoundType::SFX_ATTACK_SLASH_HIT);
        }
    }

    // Sword hits something solid (not an enemy): a hit spark whose look depends on WHAT it hit -
    // wall/ground/platform = warm sparks flung back, object (block/trap) = cold metallic sparks.
    // Once per swing, skipped if the swing already hit an enemy (or pogoed).
    if(m_isAttacking && m_tempInc >= 2 && m_wallHitId != m_attackId && m_enemyHitId != m_attackId){
        int kind = 0;
        float contactX = 0.0f, contactY = 0.0f;
        bool touched = false;
        float pushDirX = 0.0f, pushDirY = 0.0f;       // which way the player is shoved back
        float sparkDirX = m_isPlayerfacingRight ? -1.0f : 1.0f;
        if(m_slashDir == SlashDir::SIDE){
            const float originX = m_isPlayerfacingRight ? (m_player.x + m_player.w) : m_player.x;
            const float dist = probeSolidAhead(originX, m_playerHitBox.y, m_playerHitBox.h, m_isPlayerfacingRight, kind);
            if(dist <= m_playerHitBox.w){
                touched = true;
                contactX = m_isPlayerfacingRight ? originX + dist : originX - dist;
                contactY = m_playerHitBox.y + m_playerHitBox.h * 0.5f;
                pushDirX = m_isPlayerfacingRight ? -1.0f : 1.0f;     // sparks bounce back at the player
                sparkDirX = pushDirX;
            }
        } else {
            const bool up = (m_slashDir == SlashDir::UP);
            const float originY = up ? m_player.y : (m_player.y + m_player.h);
            const float dist = probeSolidVertical(originY, m_playerHitBox.x, m_playerHitBox.w, up, kind);
            if(dist <= VERT_SLASH_REACH * PlayerDetail::getInstance().slashRangeMul()){
                touched = true;
                contactX = m_playerHitBox.x + m_playerHitBox.w * 0.5f;
                contactY = up ? originY - dist : originY + dist;
                // up: shoved down. down: no bounce - the pogo is reserved for enemies / hazards / rock heads.
                pushDirY = up ? 1.0f : 0.0f;
            }
        }
        if(touched){
            m_wallHitId = m_attackId;
            if(kind == 1) m_fxParticles.emitObjectSpark(contactX, contactY, sparkDirX);
            else          m_fxParticles.emitWallSpark(contactX, contactY, sparkDirX);
            Camera::getInstance().addTrauma(0.08f);
            requestHitStop(0.03f);
            if(pushDirX != 0.0f) applyRecoil(pushDirX, 300.0f);
            if(pushDirY != 0.0f) applyRecoilY(pushDirY, UP_SLASH_PUSH_SPEED);
            Engine::Get().getAssetManager().playSound(SoundType::SFX_ATTACK_SLASH_COLLISION);
        }
    }

    // beam: constant light rumble + sparks where it ends against a solid
    if(m_isBeaming && m_beamHitBox.w > 0.0f){
        Camera::getInstance().rumble(0.08f);
        m_beamFxTimer -= dt;
        if(m_beamFxTimer <= 0.0f){
            m_beamFxTimer = 0.06f;
            const float endX = m_isPlayerfacingRight ? (m_beamHitBox.x + m_beamHitBox.w) : m_beamHitBox.x;
            m_fxParticles.emitSparkBurst(endX, m_beamHitBox.y + m_beamHitBox.h * 0.5f,
                                         m_isPlayerfacingRight ? -1.0f : 1.0f, 4, 0.9f,
                                         250.0f, 650.0f, 40.0f, 80.0f, 140, 220, 255, 70.0f);
        }
    } else {
        m_beamFxTimer = 0.0f;
    }

    TrapType type;
    gameMath::collisionSide side =gameMath::collisionSide::NONE;

    bool hazardColl =m_trapBuilder.checkHazard(m_player.x,m_player.y,
                                               m_player.w,m_player.h,type ,side);
    // dash upgrade: while dashing (and a blink after) trap hazards pass straight through the player
    if(m_dashHazardGrace > 0.0f) m_dashHazardGrace = std::max(0.0f, m_dashHazardGrace - dt);
    if(hazardColl && PlayerDetail::getInstance().dashPhasesHazards() && (m_isDashing || m_dashHazardGrace > 0.0f))
        hazardColl = false;


    unsigned int hitNow =SDL_GetTicks();

    const bool iframesOver = hitNow-PlayerDetail::getInstance().getLastHitTime() >m_invincibilityTimer;
    if(iframesOver)
        PlayerDetail::getInstance().setInvincibility(false);
    bool canBeHit = iframesOver && m_parry.invuln <= 0.0f;     // a successful parry also gives a short invulnerability

    // Always run the enemy check, even while invincible: a swing that overlaps the player during
    // i-frames is spent (attackHasHit) instead of waiting and landing the moment i-frames end.
    gameMath::collisionSide enemySide = gameMath::collisionSide::NONE;
    // PARRY: while the window is open a parryable attack is parried instead of landing (no damage, see onParrySuccess)
    EnemyParryContact parryContact;
    bool enemyHit = m_enemyBuilder.checkAttackOnPlayer(m_player.x, m_player.y, m_player.w, m_player.h,
                                                       hitNow, canBeHit && !hazardColl, enemySide,
                                                       m_parry.active(), &parryContact, m_isPlayerfacingRight ? 1.0f : -1.0f);
    if(parryContact.happened){
        onParrySuccess(parryContact.x, parryContact.y, parryContact.dirX, false,
                       parryContact.hasBox ? &parryContact.box : nullptr, parryContact.partial);
        canBeHit = false;       // everything else that frame is covered by the new i-frames
    }
    if(!enemyHit)       // bosses: their attack boxes, projectiles, rocks and ground waves
        enemyHit = m_bossBuilder.checkAttackOnPlayer(m_player.x, m_player.y, m_player.w, m_player.h,
                                                     hitNow, canBeHit && !hazardColl, enemySide);
    if(canBeHit){
        if(hazardColl)
        {
            handlePlayerHit(type, side, hitNow);
        }
        else if(enemyHit)
        {
            // reuses the same hp/i-frame logic as a trap hit, but with a lighter knockback
            handlePlayerHit(TrapType::NONE, enemySide, hitNow,
                            PLAYER_ENEMY_KNOCKBACK_SPEED, PLAYER_ENEMY_KNOCKBACK_MS);
        }
    }


    int score = m_fruitBuilder.onCollision(m_player.x,m_player.y,m_player.w,m_player.h);
    PlayerDetail::getInstance().addScore(score);
    PlayerDetail::getInstance().addFruit(score);        // fruit is the merchant's currency (1 per fruit)


    //camera + boss arena lock (normal follow camera when no fight is on)
    updateBossArena(realDt);
    m_fxParticles.update(dt);            // scaled dt: sparks hang in the air during slow motion
    updateRealtimeFx(realDt);
    if(m_combo > 0 && SDL_GetTicks() - m_lastComboHit > COMBO_WINDOW_MS) m_combo = 0;

    float Force = m_trapBuilder.checkFanForce(m_player.x,m_player.y,m_player.w,m_player.h,m_particleSystem);
    if(Force <0)
    {
        m_velocityY=0.0f;
        m_velocityY += Force;
        m_jumpCutEligible = false;
        m_isGrounded = false;
    }


    if(m_isGrounded){
        m_jumpsUsed = 0;
        m_dashUsed = false;   // dash refills on the ground (and on a pogo, see startPogo)
    }
    else if(m_jumpsUsed == 0 && m_coyoteTimer <= 0.0f){
        m_jumpsUsed = 1;   // coyote window over: the first jump is gone, only the air jump is left
    }

    updateSecretDoors();

    // boss levels: the exit stays shut (and invisible) until every boss in the level is dead
    if(!m_bossBuilder.hasLivingBoss() &&
       gameMath::checkcollision(m_player.x,m_player.y,m_checkPoint.x,m_checkPoint.y,
                                m_player.h,m_player.w,m_checkPoint.h,m_checkPoint.w)){
        triggerCheckpoint();

        if(!m_isCompleted)
            m_lastTransitionTime = SDL_GetTicks();
        m_isCompleted =true;
    }

    if(m_isCompleted && SDL_GetTicks() - m_lastTransitionTime>m_transitionDelay){
        if(m_levelTransitioning)return;
        m_levelTransitioning =true;

        Engine::Get().popOverlayState();
        Engine::Get().popOverlayState();
        if(GameData::getInstance().isDebugEnabled())
            Engine::Get().popOverlayState();
        InputDispatcher::getInstance().inputLogClear();
        Engine::Get().pushOverlayState(std::make_unique<TransitionState>(m_renderer,levelAfterCompleting(m_level)));
    }

    updateAnimation();

    m_particleSystem.update(dt);
    m_ambientParticles.update(dt);
    updateAmbience(dt);
    m_fruitBuilder.update(dt);
    m_decorBuilder.update(dt);
    m_trapBuilder.update(dt);

}

bool GameState::handleEvents(SDL_Event& event) {
//    if (m_transitioning)return true;

    if(InputUtils::IsPointerDown(event)){
        float px = 0.f, py = 0.f;
        InputUtils::GetPointerPosition(event, m_renderer, px, py);
        const int camX = (int)std::round(Camera::getInstance().getCamera().x);
        const int camY = (int)std::round(Camera::getInstance().getCamera().y);
        if(m_interactableBuilder.onPointerDown(px, py, camX, camY)){
            if(m_interactableBuilder.consumeShopRequest()) openShop();     // tapped the merchant's marker
            return true;
        }
    }

    if(InputUtils::IsBackKey(event)) {
        InputDispatcher::getInstance().setInputReleased(true);
        InputDispatcher::getInstance().inputLogClear();
        GameData::getInstance().setPaused(true);
        m_transitioning = true;
        Engine::Get().popOverlayState();//controls
        Engine::Get().popOverlayState();//HUD
        if (GameData::getInstance().isDebugEnabled())
            Engine::Get().popOverlayState();
        Engine::Get().pushState(std::make_unique<PauseState>(m_renderer, this));
        return true;
    }

    return false;
}

void GameState::handleCollision() {
    //Walls

    const float renderedHeight = (std::ceil(m_wallCollisionRect.h / (SCALE*TILE_SIZE)) *(SCALE *TILE_SIZE));
    gameMath::collisionSide wallCollisionSide;

    wallCollisionSide = gameMath::checkcollisionXY(m_player.x,m_player.y,m_wallCollisionRect.x,
                                                   m_wallCollisionRect.y,
                                                   m_player.h,m_player.w,
                                                   TILE_SIZE * SCALE,m_wallCollisionRect.w);
    if(wallCollisionSide == gameMath::collisionSide::BOTTOM)
        m_velocityY =0.0f;
    wallCollisionSide =gameMath::checkcollisionXY(m_player.x, m_player.y, m_wallCollisionRect.x,
                                                  m_wallCollisionRect.y,
                                                  m_player.h, m_player.w, renderedHeight,
                                                  TILE_SIZE * SCALE);
    if(wallCollisionSide == gameMath::collisionSide::BOTTOM)
        m_velocityY =0.0f;
    wallCollisionSide =gameMath::checkcollisionXY(m_player.x, m_player.y,
                                                  m_wallCollisionRect.x + m_wallCollisionRect.w -
                                                  TILE_SIZE * SCALE, m_wallCollisionRect.y,
                                                  m_player.h, m_player.w, renderedHeight,
                                                  TILE_SIZE * SCALE);
    if(wallCollisionSide == gameMath::collisionSide::BOTTOM)
        m_velocityY =0.0f;
    wallCollisionSide =gameMath::checkcollisionXY(m_player.x, m_player.y, m_wallCollisionRect.x,
                                                  m_wallCollisionRect.y + renderedHeight -
                                                  TILE_SIZE * SCALE,
                                                  m_player.h, m_player.w, TILE_SIZE * SCALE,
                                                  m_wallCollisionRect.w);
    if (wallCollisionSide == gameMath::collisionSide::BOTTOM)
        m_velocityY = 0.0f;
    if (wallCollisionSide == gameMath::collisionSide::TOP) {
        m_isGrounded = true;
        m_velocityY = 0.0f;
    }


    //platforms
    for(const auto& platform : m_platforms) {
        if (platform.colliderType == ColliderType::SOLID) {

            gameMath::collisionSide side = gameMath::checkcollisionXY(m_player.x, m_player.y,
                                                                      platform.x,
                                                                      platform.y,
                                                                      m_player.h, m_player.w,
                                                                      platform.h * SCALE,
                                                                      platform.w * SCALE);
            if (side == gameMath::collisionSide::TOP) {

                m_velocityY = 0.0f;
                m_isGrounded =true;
            }
            if (side == gameMath::collisionSide::BOTTOM) {
                m_velocityY = 0.0f;
            }
        } else if (platform.colliderType == ColliderType::ONE_WAY) {
            float previousBottom = m_previousY + m_player.h;
            float currentBottom = m_player.y + m_player.h;
            float platformTop = platform.y;

            // A dash pins m_velocityY to 0 and (from the ground) presses the player 1px into the platform each
            // frame. endDash() also runs on the last dash frame, so on that frame the player is 1px below the top
            // with velocityY == 0 and isDashing already false. Requiring velocityY > 0 therefore missed the catch,
            // and on the next frame previousBottom was below the top -> the player fell through.
            // Fix: catch whenever the player is NOT moving upward (>= 0), with a small tolerance for the 1px press.
            constexpr float ONE_WAY_TOLERANCE = 2.0f;
            if (m_velocityY >= 0.0f && previousBottom <= platformTop + ONE_WAY_TOLERANCE
                && currentBottom >= platformTop
                && gameMath::checkcollisionX(m_player.x, m_player.y, platform.x,
                                             platform.y,
                                             m_player.h, m_player.w, platform.h * SCALE,
                                             platform.w * SCALE)) {

                m_player.y = platformTop - m_player.h;
                m_velocityY = 0.0f;
                m_isGrounded = true;
            }

        }

    }

    //ground
    for(const auto& ground : m_grounds){
        gameMath::collisionSide groundCollisionSide=
                gameMath::checkcollisionXY(m_player.x,m_player.y,ground.x,ground.y,
                                           m_player.h,m_player.w,ground.h*SCALE,ground.w*SCALE);

        if (groundCollisionSide == gameMath::collisionSide::TOP) {
            m_isGrounded = true;
            m_velocityY = 0.0f;
        }

        if(groundCollisionSide == gameMath::collisionSide::BOTTOM){
            m_velocityY =0.0f;
        }
    }

    for(const auto& block : m_blocks){
        gameMath::collisionSide blockCollisionSide=
                gameMath::checkcollisionXY(m_player.x,m_player.y,block.rect.x,block.rect.y,
                                           m_player.h,m_player.w,block.rect.h,block.rect.w);
        if (blockCollisionSide == gameMath::collisionSide::TOP) {
            m_isGrounded = true;
            m_velocityY = 0.0f;
        }
        if(blockCollisionSide == gameMath::collisionSide::BOTTOM){
            m_velocityY =0.0f;
        }
    }
}

// true if (x,y) lies inside one of the visible 'W' level walls
bool GameState::pointInLevelWall(float x, float y) const {
    for(const auto& wall : m_levelWalls){
        if(x >= wall.x && x < wall.x + wall.w && y >= wall.y && y < wall.y + wall.h) return true;
    }
    return false;
}

// Is `probe` (a thin box just outside the player's side) touching something the player may wall-jump off?
//  yes: blocks, grounds, and the left/right world-bound strips - but ONLY where a visible 'W' wall is drawn there
//  no : the world bounds of levels that have no walls (invisible), platforms, traps, floor/ceiling
bool GameState::isWallJumpSurface(const SDL_FRect& probe) const {
    for(const auto& block : m_blocks){
        if(SDL_HasRectIntersectionFloat(&probe, &block.rect)) return true;
    }
    for(const auto& ground : m_grounds){
        const SDL_FRect r{ground.x, ground.y, ground.w * SCALE, ground.h * SCALE};
        if(SDL_HasRectIntersectionFloat(&probe, &r)) return true;
    }

    // world bounds: same left / right strips handleCollision() pushes the player out of
    const float T = TILE_SIZE * SCALE;
    const SDL_FRect& R = m_wallCollisionRect;
    const float renderedHeight = std::ceil(R.h / T) * T;
    const float probeMidY = probe.y + probe.h * 0.5f;
    const SDL_FRect leftStrip {R.x,                 R.y, T, renderedHeight};
    const SDL_FRect rightStrip{R.x + R.w - T,       R.y, T, renderedHeight};
    if(SDL_HasRectIntersectionFloat(&probe, &leftStrip)  && pointInLevelWall(R.x + T * 0.5f,       probeMidY)) return true;
    if(SDL_HasRectIntersectionFloat(&probe, &rightStrip) && pointInLevelWall(R.x + R.w - T * 0.5f, probeMidY)) return true;
    return false;
}

int GameState::getWallContactDir() const {
    const float probeY = m_player.y + m_player.h * 0.25f;     // middle half of the body, so a floor/ceiling corner doesn't count
    const float probeH = m_player.h * 0.5f;
    const SDL_FRect left {m_player.x - WALL_PROBE_W, probeY, WALL_PROBE_W, probeH};
    const SDL_FRect right{m_player.x + m_player.w,   probeY, WALL_PROBE_W, probeH};
    const bool l = isWallJumpSurface(left);
    const bool r = isWallJumpSurface(right);
    if(l && r) return m_isPlayerfacingRight ? 1 : -1;          // squeezed between two walls
    if(l) return -1;
    if(r) return 1;
    return 0;
}

// poof where a finished enemy vanished
void GameState::flushEnemyDeathEffects() {
    for(const SDL_FPoint& p : m_enemyBuilder.consumeDeathEvents()){
        m_particleSystem.emitBurst(p.x, p.y, 14, 120.0f, 340.0f, 0.35f, 0.60f, 46.0f, 255, 240, 200);
    }
    // the giant bat called helpers: a purple puff where they appear
    for(const SDL_FPoint& p : m_enemyBuilder.consumeSpawnEvents()){
        m_particleSystem.emitBurst(p.x, p.y, 22, 100.0f, 300.0f, 0.4f, 0.8f, 40.0f, 190, 110, 255);
    }
    // a smash landed: shake + dust along the floor (the shockwave's reach)
    for(const EnemyImpactEvent& e : m_enemyBuilder.consumeImpactEvents()){
        Camera::getInstance().addTrauma(ENEMY_SMASH_TRAUMA);
        // (emitLandDust draws randomFloat(rightX, leftX), so its "left" argument must be the LARGER x - the player's call does the same)
        m_particleSystem.emitLandDust(e.x + e.width * 0.5f, e.feetY, e.x - e.width * 0.5f, e.feetY);
        m_particleSystem.emitBurst(e.x, e.feetY - 10.0f, 18, 150.0f, 420.0f, 0.3f, 0.6f, 44.0f, 210, 190, 160);
    }
}

void GameState::applyRecoil(float dirX, float speed) {
    const uint32_t now = SDL_GetTicks();
    if(now < m_knockbackEndTime && now >= m_recoilEndTime) return;   // real hurt-knockback in progress: don't override
    m_velocityX = dirX * speed;
    m_recoilEndTime = now + 120;
    m_knockbackEndTime = now + 120;      // also stops the "no input -> velocityX = 0" idle reset
}

void GameState::applyRecoilY(float dirY, float speed) {
    const uint32_t now = SDL_GetTicks();
    if(now < m_knockbackEndTime && now >= m_recoilEndTime) return;   // real hurt-knockback in progress: don't override
    m_velocityY = dirY * speed;
    m_jumpCutEligible = false;
    m_isGrounded = false;
    m_recoilEndTime = now + 120;
    m_knockbackEndTime = now + 120;
}

void GameState::endDash() {
    if(!m_isDashing) return;
    m_isDashing = false;
    m_dashTimer = 0.0f;
    m_dashCooldown = DASH_COOLDOWN_S;
    if(PlayerDetail::getInstance().dashPhasesHazards()) m_dashHazardGrace = Upgrades::DASH_HAZARD_GRACE_S;
    m_velocityX = 0.0f;   // hand control back to the normal move input
}

void GameState::startPogo() {
    m_velocityY = -POGO_VELOCITY;
    m_jumpCutEligible = false;   // pogo is a fixed-height bounce, releasing jump must not shorten it
    m_isGrounded = false;
    m_pogoId = m_attackId;
    endDash();
    m_dashUsed = false;      // pogo refills the dash
    // like a trampoline: counts as the first jump, so one air jump is still available afterwards
    m_jumpsUsed = 1;
    m_jumpBufferTimer = 0.0f;
    m_coyoteTimer = 0.0f;
    m_isDoubleJumping = false;
    m_playerAction = PlayerAction::JUMP;
    m_particleSystem.emitJumpDust(m_player.x, m_player.y + m_player.h - 40.00f);
}

// Impact frame: the same hit spark art as on enemies but ~2x bigger, a radial burst of sharp streaks,
// and a white full-screen flash that lands on the first frame of the hit-stop.
void GameState::playerImpactEffect(float dirX) {
    const float cx = m_player.x + m_player.w * 0.5f;
    const float cy = m_player.y + m_player.h * 0.5f;
    m_fxParticles.emitHitSpark(cx, cy, dirX, 10, 2.0f);       // the enemy hit-spark art, doubled in size
    m_fxParticles.emitDamageBurst(cx, cy, dirX);               // shock rings, streaks, falling shards, embers
    m_impactFlash = 0.10f;                                     // white impact frame
    m_hurtVignette = 0.9f;                                     // red screen-edge pulse
    m_playerFlashEnd = SDL_GetTicks() + 220;                   // player sprite flashes white
}

void GameState::triggerSlowMo(float seconds, float minScale) {
    m_slowMoTotal = seconds;
    m_slowMoLeft = seconds;
    m_slowMoMin = minScale;
}

void GameState::updateRealtimeFx(float realDt) {
    Camera::getInstance().updateShake(realDt);
    m_comboPop = std::max(0.0f, m_comboPop - realDt * 6.0f);
    m_impactFlash = std::max(0.0f, m_impactFlash - realDt);
    m_hurtVignette = std::max(0.0f, m_hurtVignette - realDt);
    m_parryFx.update(realDt);       // real time: the flash animates while the parry hit-stop holds the world still
    updateHurtAudio();
}

void GameState::triggerHurtAudio(float intensity, unsigned int ms, bool heartbeat) {
    m_audioFxStart = SDL_GetTicks();
    m_audioFxMs = ms;
    m_audioFxIntensity = intensity;
    m_audioFxHeartbeat = heartbeat;
    m_audioFxActive = true;
    Engine::Get().getAssetManager().playBoom(0.5f + 0.5f * intensity);   // the big low thud on impact
    updateHurtAudio();
}

// Envelope (Hollow Knight feel):
//   0 - 0.25s      : fully muffled + slowed ("stunned")
//   then           : settles into a heavy, slowed, half-muffled world with the heartbeat running
//   last 0.7s      : everything eases back to normal, exactly when the invincibility ends
void GameState::updateHurtAudio() {
    if(!m_audioFxActive) return;
    AssetManager& am = Engine::Get().getAssetManager();
    const float elapsed = (float)(SDL_GetTicks() - m_audioFxStart);
    const float total = (float)m_audioFxMs;
    if(elapsed >= total){
        m_audioFxActive = false;
        am.setHearingDamage(0.0f);
        am.setHeartbeat(0.0f);
        return;
    }
    const float HOLD = 250.0f, SETTLE = 500.0f, RELEASE = 700.0f;
    const float SUSTAIN_MUFFLE = 0.55f;                                  // muffle level while sustained (no pitch/speed change on purpose)
    float level = 1.0f;                                                // 1 = full "stunned", blends down to sustain
    float envelope = 1.0f;                                             // 1 during the effect, ->0 on release
    if(elapsed > HOLD){
        const float t = std::min(1.0f, (elapsed - HOLD) / SETTLE);
        level = 1.0f - t * (1.0f - SUSTAIN_MUFFLE);
    }
    const float releaseStart = std::max(0.0f, total - RELEASE);
    if(elapsed > releaseStart){
        const float t = (elapsed - releaseStart) / std::max(1.0f, total - releaseStart);
        envelope = (1.0f - t) * (1.0f - t);
    }
    const float muffle = level * envelope * m_audioFxIntensity;
    am.setHearingDamage(muffle);
    // heartbeat only once the initial hit has passed, fading out with the release
    am.setHeartbeat((m_audioFxHeartbeat && elapsed > HOLD) ? envelope : 0.0f);
}

void GameState::requestHitStop(float seconds) {
    if(seconds > m_hitStop) m_hitStop = seconds;
}

void GameState::beginExactFreeze(float seconds) {
    FrameClock::freeze();                                   // render code now reads the tick of the clash
    m_exactFreeze   = true;
    m_exactFreezeMs = (unsigned int)(seconds * 1000.0f + 0.5f);
    m_hitStop       = std::max(m_hitStop, seconds);
    m_parryFx.holdAtPeak();                                 // the spark is at full size on the frozen frame
    // a burst that was spawned this very frame is still a dot: let it open up a touch so the frozen frame shows a burst
    m_fxParticles.update(0.04f);
    m_particleSystem.update(0.04f);
}

void GameState::endExactFreeze() {
    if(!m_exactFreeze) return;
    m_exactFreeze = false;
    const uint32_t nowT = SDL_GetTicks();
    const uint32_t ms   = nowT - FrameClock::frozenAt();    // real time that passed behind the freeze
    FrameClock::thaw();
    m_parryFx.release();                                    // the spark now plays out and fades

    m_aniLastTime = nowT;                                   // the player / slash animation resumes from the frozen frame
    m_enemyBuilder.shiftTimers(ms);
    m_bossBuilder.shiftTimers(ms);
    if(m_hurtAnimEndTime)    m_hurtAnimEndTime    += ms;
    if(m_knockbackEndTime)   m_knockbackEndTime   += ms;
    if(m_recoilEndTime)      m_recoilEndTime      += ms;
    if(m_playerFlashEnd)     m_playerFlashEnd     += ms;
    if(m_lastComboHit)       m_lastComboHit       += ms;    // the combo must not run out behind the freeze
    if(m_healCooldownEndTime)m_healCooldownEndTime+= ms;
    if(m_audioFxActive)      m_audioFxStart       += ms;    // hurt-audio envelope is tied to the hit i-frames
    PlayerDetail& pd = PlayerDetail::getInstance();
    if(pd.isInvincible() && pd.getLastHitTime()) pd.setLastHitTime(pd.getLastHitTime() + ms);   // hit i-frames don't drain during the freeze
}

void GameState::flushEnemyHitEffects() {
    for(const EnemyHitEvent& e : m_enemyBuilder.consumeHitEvents()){
        onEnemyHit(e);
    }
    for(const EnemyHitEvent& e : m_bossBuilder.consumeHitEvents()){
        onEnemyHit(e);
    }
}

// One landed player hit. Melee hits build the combo and escalate sparks / shake / hit-stop with it;
// beam ticks only spark + rumble (they fire ~11x/s and must not count as combo hits).
void GameState::onEnemyHit(const EnemyHitEvent& e) {
    Camera& cam = Camera::getInstance();

    if(e.isBeam){
        m_fxParticles.emitSparkBurst(e.x, e.y, e.dirX, 5, 0.9f, 300.0f, 800.0f, 50.0f, 90.0f,
                                     120, 230, 255, 90.0f);
        cam.rumble(0.10f);
        return;
    }
    if(e.isReflect){      // a parried projectile hit its thrower: sparks and a thump, but no combo / recoil / pogo
        m_fxParticles.emitSparkBurst(e.x, e.y, e.dirX, 8, 1.0f, 300.0f, 800.0f, 50.0f, 90.0f,
                                     255, 235, 170, 90.0f);
        Engine::Get().getAssetManager().playSound(SoundType::SFX_ATTACK_SLASH_HIT);
        cam.addTrauma(0.18f);
        requestHitStop(0.05f);
        return;
    }

    const uint32_t now = SDL_GetTicks();
    if(now - m_lastComboHit > COMBO_WINDOW_MS) m_combo = 0;
    {
        const float pushSpeed = (m_combo + 1) % COMBO_FINISHER_EVERY == 0 ? 450.0f : 300.0f;
        switch(m_slashDir){
            case SlashDir::SIDE: applyRecoil(m_isPlayerfacingRight ? -1.0f : 1.0f, pushSpeed); break;
            case SlashDir::UP:   applyRecoilY(1.0f, pushSpeed + 20.0f); break;      // shoved down
            case SlashDir::DOWN: if(m_pogoId != m_attackId) startPogo(); break;      // pogo off the enemy
        }
    }
    m_combo++;
    m_lastComboHit = now;
    m_comboPop = 1.0f;
    m_enemyHitId = m_attackId;

    const float k = std::min(m_combo, 10) / 10.0f;          // 0.1 .. 1.0

    m_fxParticles.emitHitSpark(e.x, e.y, e.dirX, m_combo);
    Engine::Get().getAssetManager().playSound(SoundType::SFX_ATTACK_SLASH_HIT);
    cam.kick(e.dirX * (6.0f + 8.0f * k));                   // view lurches the way the enemy is shoved
    cam.addTrauma(0.15f + 0.25f * k);
    float stop = e.killed ? 0.10f : 0.045f + 0.02f * k;

    if(m_combo % COMBO_FINISHER_EVERY == 0){                // finisher beat
        cam.addTrauma(0.35f);
        stop = std::max(stop, 0.09f);
        // (the finisher ring burst art is played from ParticleSystem::emitHitSpark on every 5th hit)
    }
    requestHitStop(stop);
}

// "x7" counter, top-right, pops on every hit and fades out when the combo window is about to close
void GameState::renderComboCounter(SDL_Renderer* renderer) {
    if(m_combo < 2 || m_isDead || !m_font) return;
    const uint32_t age = SDL_GetTicks() - m_lastComboHit;
    if(age > COMBO_WINDOW_MS) return;

    if(!m_comboTexture || m_comboTexValue != m_combo){
        if(m_comboTexture){ SDL_DestroyTexture(m_comboTexture); m_comboTexture = nullptr; }
        char buf[16];
        SDL_snprintf(buf, sizeof(buf), "x%d", m_combo);
        SDL_Surface* s = TTF_RenderText_Solid(m_font, buf, SDL_strlen(buf), {255,255,255,255});
        if(!s) return;
        m_comboTexture = SDL_CreateTextureFromSurface(renderer, s);
        m_comboTexW = (float)s->w;
        m_comboTexH = (float)s->h;
        SDL_DestroySurface(s);
        m_comboTexValue = m_combo;
        if(m_comboTexture) SDL_SetTextureScaleMode(m_comboTexture, SDL_SCALEMODE_NEAREST);
    }
    if(!m_comboTexture) return;

    const int c = std::min(m_combo, 10);
    SDL_SetTextureColorMod(m_comboTexture, 255, (Uint8)std::max(120, 255 - c * 14), (Uint8)std::max(40, 220 - c * 18));
    const unsigned int fadeMs = 300;
    float alpha = 1.0f;
    if(age > COMBO_WINDOW_MS - fadeMs) alpha = (float)(COMBO_WINDOW_MS - age) / (float)fadeMs;
    SDL_SetTextureAlphaMod(m_comboTexture, (Uint8)(alpha * 255.0f));

    const float scale = 1.8f + 0.7f * m_comboPop;
    const float w = m_comboTexW * scale, h = m_comboTexH * scale;
    const float screenW = Camera::getInstance().getCamera().w;
    SDL_FRect dst{screenW - 60.0f - w, 100.0f, w, h};
    SDL_RenderTexture(renderer, m_comboTexture, nullptr, &dst);
}

void GameState::startPlayerDeath() {
    m_deathPlayerRect = {m_player.x, m_player.y, m_player.w, m_player.h};
    Camera::getInstance().addTrauma(0.7f);
    m_slowMoLeft = 0.0f; m_timeScale = 1.0f;
    triggerHurtAudio(1.0f, 2400, false);
    m_hitStop = 0.0f;
    if(m_exactFreeze) endExactFreeze();
    m_parry.clear(); m_parryFx.clear(); m_endSlashAfterFreeze = false;
    m_combo = 0;
    m_isDead = true;
    m_deathPopped = false;
    m_deathTimer = 0.0f;
    m_deathDir = m_isPlayerfacingRight ? -1.0f : 1.0f;   // tumble backwards

    // cancel everything the player was in the middle of
    m_isAttacking = false;
    m_tempInc = 0;
    m_isBeaming = false;
    m_beamHitBox = {0.0f,0.0f,0.0f,0.0f};
    m_playerHitBox = {0.0f,0.0f,0.0f,0.0f};
    m_isDoubleJumping = false;
    m_doubleJumpFrame = 0;
    m_wallDir = 0; m_wallCoyoteTimer = 0.0f; m_wallJumpLockTimer = 0.0f;
    endDash();
    m_velocityX = 0.0f;
    m_velocityY = 0.0f;
    m_knockbackEndTime = 0;
}

void GameState::updateDeath(float dt) {
    m_deathTimer += dt;
    m_fxParticles.update(dt);
    updateRealtimeFx(dt);

    // swallow buffered presses so they don't fire the instant the player respawns
    InputDispatcher::getInstance().consumeJumpPressed();
    InputDispatcher::getInstance().consumeAttack();
    InputDispatcher::getInstance().consumeHeal();
    InputDispatcher::getInstance().consumeDash();

    if(m_deathTimer >= PLAYER_DEATH_FREEZE_S){
        if(!m_deathPopped){
            m_deathPopped = true;
            m_velocityY = -PLAYER_DEATH_POP_SPEED;
            float cx = m_player.x + m_player.w * 0.5f, cy = m_player.y + m_player.h * 0.5f;
            uint8_t r = 255, g = 255, b = 255;
            switch(PlayerDetail::getInstance().getPlayerSkin()){
                case PlayerSkin::YELLOW: r = 255; g = 220; b = 90;  break;
                case PlayerSkin::BLUE:   r = 90;  g = 170; b = 255; break;
                case PlayerSkin::RED:    r = 255; g = 90;  b = 90;  break;
                case PlayerSkin::GREEN:  r = 110; g = 230; b = 120; break;
            }
            m_particleSystem.emitBurst(cx, cy, 22, 180.0f, 480.0f, 0.45f, 0.80f, 56.0f, r, g, b);
        }
        // no collision: the body falls straight through the floor and off the bottom of the screen
        m_velocityY += m_gravity * dt;
        m_player.y += m_velocityY * dt;
    }

    // the world keeps running. Enemies are handed a far-away "player" so they drop aggro and walk
    // home instead of attacking the body.
    m_trapBuilder.updatePath(dt);
    SDL_FRect farAway{-100000.0f, -100000.0f, m_player.w, m_player.h};
    m_enemyBuilder.update(dt, farAway, m_wallCollisionRect, m_grounds, m_platforms, m_blocks);
    flushEnemyDeathEffects();
    m_bossBuilder.setPlayerInfo(BossPlayerInfo{false, false, true});
    m_bossBuilder.update(dt, m_deathPlayerRect, m_wallCollisionRect, m_grounds, m_platforms, m_blocks);   // keeps targeting where the player fell
    flushBossEffects();

    m_particleSystem.update(dt);
    m_ambientParticles.update(dt);
    updateAmbience(dt);
    m_fruitBuilder.update(dt);
    m_decorBuilder.update(dt);
    m_trapBuilder.update(dt);

    if(m_deathTimer >= PLAYER_DEATH_TOTAL_S) openRespawnScreen();
}

void GameState::openRespawnScreen() {
    if(m_respawnScreenOpen) return;
    m_respawnScreenOpen = true;
    // same hand-over as the pause menu: release input, drop the gameplay overlays, put a menu state on top
    InputDispatcher::getInstance().setInputReleased(true);
    InputDispatcher::getInstance().inputLogClear();
    GameData::getInstance().setPaused(true);
    Engine::Get().popOverlayState();//controls
    Engine::Get().popOverlayState();//HUD
    if (GameData::getInstance().isDebugEnabled())
        Engine::Get().popOverlayState();
    Engine::Get().pushState(std::make_unique<RespawnState>(m_renderer, this, hasReachedCheckpoint()));
}

void GameState::completeRespawn() {
    m_respawnScreenOpen = false;
    respawnPlayer();
}

void GameState::respawnPlayer() {
    m_combo = 0;
    m_slowMoLeft = 0.0f; m_timeScale = 1.0f;
    m_isDead = false;
    m_deathTimer = 0.0f;
    m_deathPopped = false;

    PlayerDetail::getInstance().setPlayerHP(PlayerDetail::getInstance().getMaxHP());   // full hearts, upgrades included
    if(hasReachedCheckpoint()){
        // stand on the checkpoint that was reached
        m_player.setPosition(m_checkPoint.x + m_checkPoint.w * 0.5f - m_player.w * 0.5f,
                             m_checkPoint.y + m_checkPoint.h - m_player.h - 6.0f, P_scale);
    }else{
        m_player.setPosition(m_respawnX, m_respawnY, P_scale);
    }
    m_coyoteTimer = 0.0f;
    m_jumpBufferTimer = 0.0f;
    m_wallDir = 0; m_wallCoyoteTimer = 0.0f; m_wallJumpLockTimer = 0.0f;

    m_velocityX = 0.0f;
    m_velocityY = 0.0f;
    m_isGrounded = false;
    m_jumpsUsed = 0;
    endDash();
    m_dashUsed = false;
    m_dashCooldown = 0.0f;
    m_dashHazardGrace = 0.0f;
    m_playerAction = PlayerAction::IDLE;
    m_hurtAnimEndTime = 0;
    m_knockbackEndTime = 0;
    resetBossFight();
}

void GameState::handlePlayerHit(TrapType hazardType, gameMath::collisionSide side, unsigned int now,
                                float knockbackStrength, unsigned int knockbackDurationMs) {

    PlayerDetail::getInstance().setLastHitTime(now);

    // Pisuke's gift: a hit that would finish you on your last heart leaves you standing instead (once per level)
    if(PlayerDetail::getInstance().getPlayerHP() <= 1 && PlayerDetail::getInstance().consumeLastStand()){
        m_particleSystem.emitHealSparkle(m_player.x + m_player.w * 0.5f, m_player.y);
        m_particleSystem.emitHealSparkle(m_player.x + m_player.w * 0.5f, m_player.y + m_player.h * 0.5f);
    } else {
        PlayerDetail::getInstance().subPlayerHP(1);
    }

    PlayerDetail::getInstance().setInvincibility(true);
    m_hurtAnimEndTime = now + HURT_ANIM_MS;
    m_knockbackEndTime = now + knockbackDurationMs;
    endDash();
    const float KNOCK_H = knockbackStrength, KNOCK_V = knockbackStrength;
    switch(side){
        case gameMath::collisionSide::TOP:    m_velocityY = -KNOCK_V; break; // pushed up
        case gameMath::collisionSide::BOTTOM: m_velocityY =  KNOCK_V; break; // pushed down
        case gameMath::collisionSide::LEFT:   m_velocityX = -KNOCK_H; break; // pushed left
        case gameMath::collisionSide::RIGHT:  m_velocityX =  KNOCK_H; break; // pushed right
        default: break;
    }
    m_isGrounded = false;

    // feedback: shake (+ a kick the way the player is shoved), brief freeze, combo is broken
    Camera::getInstance().addTrauma(0.6f);
    Camera::getInstance().kick(side == gameMath::collisionSide::LEFT ? -12.0f :
                               side == gameMath::collisionSide::RIGHT ? 12.0f : 0.0f);
    requestHitStop(0.12f);
    m_combo = 0;
    playerImpactEffect(side == gameMath::collisionSide::LEFT ? -1.0f : 1.0f);
    triggerSlowMo(1.1f, 0.30f);        // after the 0.12s freeze: ~1s of slow motion easing back to normal
    triggerHurtAudio(0.9f, (unsigned int)m_invincibilityTimer, true);   // lasts exactly as long as the invincibility
}

// Magic is earned only by hitting: a flat amount per slash that lands on an enemy, a (smaller) one per boss hit.
// The beam never pays magic (it costs magic), and neither do parries or time.
void GameState::awardHitMagic(int enemyHits, int bossHits){
    if(enemyHits <= 0 && bossHits <= 0) return;
    PlayerDetail::getInstance().addMagic((float)std::max(0, enemyHits) * Upgrades::MAGIC_PER_ENEMY_HIT +
                                         (float)std::max(0, bossHits)  * Upgrades::MAGIC_PER_BOSS_HIT);
}

// The merchant was used: hand the screen over to the shop exactly like the pause menu does
// (release the controls, drop the gameplay overlays, push a menu state; ShopState puts everything back).
void GameState::openShop(){
    InputDispatcher::getInstance().setInputReleased(true);
    InputDispatcher::getInstance().inputLogClear();
    GameData::getInstance().setPaused(true);
    Engine::Get().popOverlayState();//controls
    Engine::Get().popOverlayState();//HUD
    if (GameData::getInstance().isDebugEnabled())
        Engine::Get().popOverlayState();
    Engine::Get().pushState(std::make_unique<ShopState>(m_renderer, this));
}

void GameState::triggerCheckpoint(){
    if(m_checkPoint.aniType == CheckPointAni::FLAG_OUT)return;
    m_checkPoint.aniType = m_checkPoint.aniType == CheckPointAni::NO_FLAG ? CheckPointAni::FLAG_OUT:CheckPointAni::FLAG_IDLE;
}

bool GameState::tryHeal(unsigned int now) {
    if(now < m_healCooldownEndTime) return false;
    if(PlayerDetail::getInstance().getMagic() < HEAL_MAGIC_COST) return false;
    if(PlayerDetail::getInstance().getPlayerHP() >= PlayerDetail::getInstance().getMaxHP()) return false;

    PlayerDetail::getInstance().subMagic(HEAL_MAGIC_COST);
    PlayerDetail::getInstance().addPlayerHP(HEAL_AMOUNT);
    m_healCooldownEndTime = now + HEAL_COOLDOWN_MS;
    return true;
}

namespace {
    inline bool verticalOverlap(float y1, float h1, float y2, float h2) {
        return y1 < y2 + h2 && y1 + h1 > y2;
    }
}

float GameState::computeBeamLength(float originX, float beamY, float beamH, bool facingRight) {

    const float leftWall  = m_wallCollisionRect.x + TILE_SIZE * SCALE;
    const float rightWall = m_wallCollisionRect.x + m_wallCollisionRect.w - TILE_SIZE * SCALE;

    float maxLength = facingRight ? (rightWall - originX) : (originX - leftWall);
    if(maxLength < 0.0f) maxLength = 0.0f;

    auto clip = [&](float solidX, float solidW, float solidY, float solidH){
        if(!verticalOverlap(beamY, beamH, solidY, solidH)) return;
        if(facingRight){
            if(solidX >= originX){
                float dist = solidX - originX;
                if(dist < maxLength) maxLength = dist;
            }
        } else {
            float solidRight = solidX + solidW;
            if(solidRight <= originX){
                float dist = originX - solidRight;
                if(dist < maxLength) maxLength = dist;
            }
        }
    };

    for(const auto& ground : m_grounds){
        clip(ground.x, ground.w * SCALE, ground.y, ground.h * SCALE);
    }
    for(const auto& block : m_blocks){
        clip(block.rect.x, block.rect.w, block.rect.y, block.rect.h);
    }
    for(const auto& platform : m_platforms){
        if(platform.colliderType != ColliderType::SOLID) continue;
        clip(platform.x, platform.w * SCALE, platform.y, platform.h * SCALE);
    }

    return maxLength;
}

float GameState::probeSolidAhead(float originX, float y, float h, bool facingRight, int& kind) {
    const float leftWall  = m_wallCollisionRect.x + TILE_SIZE * SCALE;
    const float rightWall = m_wallCollisionRect.x + m_wallCollisionRect.w - TILE_SIZE * SCALE;
    float best = facingRight ? (rightWall - originX) : (originX - leftWall);
    if(best < 0.0f) best = 0.0f;
    kind = 0;

    auto clip = [&](float sx, float sw, float sy, float sh, int k){
        if(!verticalOverlap(y, h, sy, sh)) return;
        float dist;
        if(facingRight){ if(sx < originX) return; dist = sx - originX; }
        else { const float sr = sx + sw; if(sr > originX) return; dist = originX - sr; }
        if(dist < best){ best = dist; kind = k; }
    };
    for(const auto& ground : m_grounds)  clip(ground.x, ground.w * SCALE, ground.y, ground.h * SCALE, 0);
    for(const auto& platform : m_platforms){
        // solid AND one-way platforms: the sword hits them either way (one-way is only passable for the player)
        if(platform.colliderType != ColliderType::SOLID && platform.colliderType != ColliderType::ONE_WAY) continue;
        clip(platform.x, platform.w * SCALE, platform.y, platform.h * SCALE, 0);
    }
    for(const auto& block : m_blocks)    clip(block.rect.x, block.rect.w, block.rect.y, block.rect.h, 1);
    // use the TrapBuilder's own traps: they hold the live (moving) positions, GameState::m_traps is a stale copy
    const std::vector<Trap>& liveTraps = m_trapBuilder.getTraps();
    for(int i = 0; i < (int)liveTraps.size(); i++){
        // any trap that is solid by type (moving/falling platform, rock head, fire) OR set to a SOLID / ONE_WAY collider
        const Trap& t = liveTraps[i];
        const bool hittable = m_trapBuilder.isSolid(i) || t.colliderType == ColliderType::SOLID ||
                              t.colliderType == ColliderType::ONE_WAY;
        if(!hittable) continue;
        SDL_FRect box = m_trapBuilder.getTrapCollisionBox(t);
        clip(box.x, box.w, box.y, box.h, 1);
    }
    return best;
}

float GameState::probeSolidVertical(float originY, float x, float w, bool up, int& kind) {
    // levels are walled in at the sides; above / below the world there is nothing to hit, so start from "far"
    float best = VERT_SLASH_REACH + 1000.0f;
    kind = 0;
    auto horizontalOverlap = [&](float sx, float sw){ return x < sx + sw && x + w > sx; };
    auto clip = [&](float sx, float sw, float sy, float sh, int k){
        if(!horizontalOverlap(sx, sw)) return;
        float dist;
        if(up){ const float sb = sy + sh; if(sb > originY) return; dist = originY - sb; }
        else  { if(sy < originY) return; dist = sy - originY; }
        if(dist < best){ best = dist; kind = k; }
    };
    for(const auto& ground : m_grounds)  clip(ground.x, ground.w * SCALE, ground.y, ground.h * SCALE, 0);
    for(const auto& platform : m_platforms){
        if(platform.colliderType != ColliderType::SOLID && platform.colliderType != ColliderType::ONE_WAY) continue;
        clip(platform.x, platform.w * SCALE, platform.y, platform.h * SCALE, 0);
    }
    for(const auto& block : m_blocks)    clip(block.rect.x, block.rect.w, block.rect.y, block.rect.h, 1);
    const std::vector<Trap>& liveTraps = m_trapBuilder.getTraps();
    for(int i = 0; i < (int)liveTraps.size(); i++){
        const Trap& t = liveTraps[i];
        const bool hittable = m_trapBuilder.isSolid(i) || t.colliderType == ColliderType::SOLID ||
                              t.colliderType == ColliderType::ONE_WAY;
        if(!hittable) continue;
        SDL_FRect box = m_trapBuilder.getTrapCollisionBox(t);
        clip(box.x, box.w, box.y, box.h, 1);
    }
    return best;
}

// ---- parry ----------------------------------------------------------------------------------------------------
// The parry is the slash: a slash that starts opens a ~7 frame window (m_parry.open() in handlePhysicAndInput). What is
// parryable, and the stagger, are on the enemy / boss side; this is only the player's feedback.
// A parry landed (enemy attack, thrown object, boss strike or boss QTE dash). (x, y) = contact point in world space,
// dirX = +1 / -1 from the player toward what was parried. The feel comes from stacking all of this on one frame:
// hit-stop (player AND enemy freeze) + flash + sparks + shake + a sharp clink at a random pitch + the magic reward.
// Where the TIP of the player's slash meets the attack box: the point of the box nearest to the slash's leading edge.
//   side slash: the leading edge is the far x of the slash box (facing right = right edge), at the slash's mid height
//   up / down slash: the top / bottom edge of the slash box, at its centre x
// If the tip is already inside the attack box the contact is the tip itself; if the box has not quite been reached yet
// (the parry reaches PARRY_REACH_PAD early) it snaps to the box's near edge. Always inside the attack box.
bool GameState::slashTipContact(const SDL_FRect& atk, float& outX, float& outY) const {
    const SDL_FRect& s = m_playerHitBox;
    if(!m_isAttacking || s.w <= 0.0f || s.h <= 0.0f) return false;
    float tipX, tipY;
    if(m_slashDir == SlashDir::SIDE){
        tipX = m_isPlayerfacingRight ? (s.x + s.w) : s.x;
        tipY = s.y + s.h * 0.5f;
    } else {
        tipX = s.x + s.w * 0.5f;
        tipY = (m_slashDir == SlashDir::UP) ? s.y : (s.y + s.h);
    }
    outX = std::clamp(tipX, atk.x, atk.x + atk.w);
    outY = std::clamp(tipY, atk.y, atk.y + atk.h);
    return true;
}

// A parry landed (enemy attack, thrown object, boss strike or boss QTE dash). (x, y) = fallback contact point in world
// space, dirX = +1 / -1 from the player toward what was parried. When the parried attack box is known, the contact is where
// the tip of the slash meets it, and the white tip spark (half a screen wide) spawns exactly there. The feel comes from
// stacking all of this on one frame: hit-stop (player AND attacker hold their clash pose) + flash + sparks + shake + a sharp
// clink at a random pitch + the magic reward. A `partial` parry (deflected, but the attack has more strikes coming) plays
// the same freeze / spark / clink, with lighter i-frames, push and reward, and ends the slash so the next strike can be parried.
void GameState::onParrySuccess(float x, float y, float dirX, bool big, const SDL_FRect* attackBox, bool partial) {
    float cx = x, cy = y;
    if(attackBox) slashTipContact(*attackBox, cx, cy);

    m_parry.succeed();                                            // closes the window, starts the i-frames
    if(partial) m_parry.invuln = PARRY_INVULN_PARTIAL_S;          // short: the next strike still has to be parried
    Camera& cam = Camera::getInstance();

    m_parryFx.spawn(cx, cy, dirX, big);
    m_parryFx.spawnTipSpark(cx, cy);
    m_fxParticles.emitSparkBurst(cx, cy, dirX, big ? 12 : 8, 1.1f, 350.0f, 950.0f, 50.0f, 100.0f,
                                 255, 240, 200, 100.0f);
    m_particleSystem.emitBurst(cx, cy, big ? 30 : 18, 160.0f, 520.0f, 0.20f, 0.45f, 24.0f, 255, 255, 255);

    cam.kick(dirX * (big ? 14.0f : 9.0f));
    cam.addTrauma(big ? 0.38f : 0.24f);

    AssetManager& assets = Engine::Get().getAssetManager();
    const float pitch = PARRY_PITCH_MIN + (PARRY_PITCH_MAX - PARRY_PITCH_MIN) * ((float)(SDL_GetTicks() % 997u) / 996.0f);
    assets.playSoundPitched(SoundType::SFX_PARRY, 1.0f, big ? pitch * 0.92f : pitch);

    // (a parry no longer gives magic: only kills do. PARRY_MAGIC_REWARD in utils/Parry.h is unused now)
    m_playerFlashEnd = SDL_GetTicks() + 90;                       // player sprite flashes white for a beat
    applyRecoil(-dirX, partial ? PARRY_PLAYER_PUSH * PARRY_PARTIAL_PUSH_MUL : PARRY_PLAYER_PUSH);   // both bodies are shoved apart
    if(partial) m_endSlashAfterFreeze = true;
    else        triggerSlowMo(big ? PARRY_SLOWMO_S * 1.4f : PARRY_SLOWMO_S, big ? PARRY_SLOWMO_MIN * 0.7f : PARRY_SLOWMO_MIN);   // after the freeze

    // LAST, once everything of the clash is on screen: freeze that exact frame (not just a slow-down)
    beginExactFreeze(partial ? PARRY_HITSTOP_PARTIAL_S : (big ? PARRY_HITSTOP_BIG_S : PARRY_HITSTOP_S));
}

void GameState::tryBeam(float dt) {
    float drain = BEAM_MAGIC_DRAIN_PER_SEC * PlayerDetail::getInstance().beamCostMul() * dt;   // beam upgrades make it cheaper
    if(PlayerDetail::getInstance().getMagic() < drain){
        // ran out mid-channel - force it to stop
        m_isBeaming = false;
        InputDispatcher::getInstance().setBeaming(false);
        m_beamHitBox = {0.0f,0.0f,0.0f,0.0f};
        return;
    }
    PlayerDetail::getInstance().subMagic(drain);
    m_isBeaming = true;

    float beamY = m_player.y;
    float beamH = m_player.h;
    float originX = m_isPlayerfacingRight ? (m_player.x + m_player.w) : m_player.x;

    float length = computeBeamLength(originX, beamY, beamH, m_isPlayerfacingRight);

    m_beamHitBox.y = beamY;
    m_beamHitBox.h = beamH;
    m_beamHitBox.w = length;
    m_beamHitBox.x = m_isPlayerfacingRight ? originX : (originX - length);

    // TODO: no beam sprite yet - resolve damage against m_enemies here once
    // enemy hp hookup exists.
}

void GameState::updateAnimation() {
    if(SDL_GetTicks() < m_hurtAnimEndTime) m_playerAction = PlayerAction::HURT;
    switch(m_playerAction){
        case IDLE:
            m_Animation.startIndex=0;
            m_Animation.lastIndex =3;
            break;
        case MOVINGLEFT:
        case MOVINGRIGHT:
            m_Animation.startIndex=4;
            m_Animation.lastIndex =10;
            break;
        case JUMP:
            m_Animation.startIndex=11;
            m_Animation.lastIndex =13;
            break;
        case HURT:
            m_Animation.startIndex=14;
            m_Animation.lastIndex =16;
            break;
        case CROUCHING:
            m_Animation.startIndex=17;
            m_Animation.lastIndex =23;
            break;

    }

    m_aniNowTime = SDL_GetTicks();
    if(m_aniNowTime - m_aniLastTime > m_aniframeDelay){
        if(m_isAttacking){
            m_tempInc++;
            if(m_tempInc >4) {
                m_tempInc = 0;
                m_isAttacking =false;
            }

        }

        if(m_isDoubleJumping){
            m_doubleJumpFrame++;
            if(m_doubleJumpFrame > DOUBLE_JUMP_LAST_FRAME){
                m_doubleJumpFrame = 0;
                m_isDoubleJumping = false;
            }
        }

        if(m_currentFrame < m_Animation.startIndex)
            m_currentFrame = m_Animation.startIndex;
        if(m_currentFrame < m_Animation.lastIndex)
            m_currentFrame++;
        else
            m_currentFrame = m_Animation.startIndex;
        m_aniLastTime = m_aniNowTime;
    }


    switch(m_checkPoint.aniType){
        case CheckPointAni::NO_FLAG:
            m_checkPoint.ani.startIndex = 0;
            m_checkPoint.ani.lastIndex = 0;
            break;
        case CheckPointAni::FLAG_OUT:
            m_checkPoint.ani.startIndex =0;
            m_checkPoint.ani.lastIndex =24;
            break;
        case CheckPointAni::FLAG_IDLE:
            m_checkPoint.ani.startIndex =0;
            m_checkPoint.ani.lastIndex =9;
    }
    uint32_t nowTime = SDL_GetTicks();
    if(nowTime - m_checkPoint.aniLastTime > m_aniframeDelay){
        m_checkPoint.aniLastTime = nowTime;

        if(m_checkPoint.currentFrame < m_checkPoint.ani.startIndex)
            m_checkPoint.currentFrame = m_checkPoint.ani.startIndex;

        if(m_checkPoint.currentFrame < m_checkPoint.ani.lastIndex){
            m_checkPoint.currentFrame++;
        }
        else{
            if(m_checkPoint.aniType == CheckPointAni::FLAG_OUT){
                m_checkPoint.aniType = CheckPointAni::FLAG_IDLE;
                m_checkPoint.currentFrame = 0;
            }
            else if(m_checkPoint.aniType == CheckPointAni::FLAG_IDLE){
                m_checkPoint.currentFrame = m_checkPoint.ani.startIndex;
            }
        }
    }

}

void GameState::handlePhysicAndInput(float dt) {



    if(m_wasGrounded && m_isGrounded){
        m_particleSystem.emitLandDust(m_player.x+20.00f, m_player.y+m_player.h-50.00f,
                                      m_player.x-40.00f, m_player.y+m_player.h-50.00f);
        m_wasGrounded =false;
    }
    bool inKnockback = SDL_GetTicks() < m_knockbackEndTime;
    const bool inRecoil = SDL_GetTicks() < m_recoilEndTime;
    if(inRecoil) m_velocityX *= std::exp(-8.0f * dt);   // push-back eases out

    // wall contact (wall jump / slide): only while airborne and not mid-dash
    m_wallDir = (m_isGrounded || m_isDashing) ? 0 : getWallContactDir();
    if(inKnockback || inRecoil) m_wallJumpLockTimer = 0.0f;       // getting hit cancels the wall-jump kick
    const bool wallJumpLocked = m_wallJumpLockTimer > 0.0f;
    if(wallJumpLocked) m_wallJumpLockTimer = std::max(0.0f, m_wallJumpLockTimer - dt);

    if(!inKnockback && !wallJumpLocked)
    {
        if (!InputDispatcher::getInstance().movingLeft &&
            !InputDispatcher::getInstance().movingRight) {
            m_playerAction = PlayerAction::IDLE;
            m_velocityX = 0.0f;
        }
    }

    if(InputDispatcher::getInstance().movingLeft && !inRecoil && !wallJumpLocked){
        m_isPlayerfacingRight =false;
        m_playerAction=PlayerAction::MOVINGLEFT;
        m_velocityX = -400.00f;
        m_walkTimer += dt;
        if(m_isGrounded){
            if(m_walkTimer >0.2){
                m_walkTimer =0.00f;
                m_particleSystem.emitLeftDust(m_player.x+20.00f, m_player.y+m_player.h-50.00f);
                m_particleSystem.emitLeftDust(m_player.x+20.00f, m_player.y+m_player.h-50.00f);
                m_particleSystem.emitLeftDust(m_player.x+20.00f, m_player.y+m_player.h-50.00f);
            }
        }
        else{
            m_walkTimer =0.00f;
        }
    }

    if(InputDispatcher::getInstance().movingRight && !inRecoil && !wallJumpLocked){
        m_isPlayerfacingRight =true;
        m_playerAction=PlayerAction::MOVINGRIGHT;
        m_velocityX=400.00f;

        m_walkTimer += dt;
        if(m_isGrounded){
            if(m_walkTimer >0.2){
                m_walkTimer =0.00f;
                m_particleSystem.emitRightDust(m_player.x-40.00f, m_player.y+m_player.h-50.00f);
                m_particleSystem.emitRightDust(m_player.x-40.00f, m_player.y+m_player.h-50.00f);
                m_particleSystem.emitRightDust(m_player.x-40.00f, m_player.y+m_player.h-50.00f);
            }
        }
        else{
            m_walkTimer =0.00f;
        }
    }

    if(wallJumpLocked) m_velocityX = m_wallJumpDir * WALL_JUMP_SPEED_X;   // the kick off the wall

    // Footsteps: only while actually walking on the ground. playSoundIfIdle() ignores the call
    // while the previous step clip is still playing, so steps queue up one after another and
    // every clip plays for its full length (no per-frame spam, no cut-offs).
    if((InputDispatcher::getInstance().movingLeft || InputDispatcher::getInstance().movingRight)
       && m_isGrounded && !inKnockback && !m_isDashing){
        Engine::Get().getAssetManager().playSoundIfIdle(Engine::Get().getAssetManager().getFootstepSound());   // surface of this level
    }

    const bool jumpPressed = InputDispatcher::getInstance().consumeJumpPressed();

    // Coyote time: for COYOTE_TIME_S after walking off a ledge the first (full) jump still works.
    // Jump buffer: a press made up to JUMP_BUFFER_S before landing fires the moment the player touches down.
    if(m_isGrounded)               m_coyoteTimer = COYOTE_TIME_S;
    else if(m_coyoteTimer > 0.0f)  m_coyoteTimer = std::max(0.0f, m_coyoteTimer - dt);
    if(jumpPressed)                      m_jumpBufferTimer = JUMP_BUFFER_S;
    else if(m_jumpBufferTimer > 0.0f)    m_jumpBufferTimer = std::max(0.0f, m_jumpBufferTimer - dt);

    // Wall coyote: for WALL_COYOTE_S after leaving a real wall the wall jump still works.
    if(m_wallDir != 0){ m_wallCoyoteTimer = WALL_COYOTE_S; m_wallCoyoteDir = m_wallDir; }
    else if(m_wallCoyoteTimer > 0.0f) m_wallCoyoteTimer = std::max(0.0f, m_wallCoyoteTimer - dt);
    if(m_isGrounded) m_wallCoyoteTimer = 0.0f;

    // m_jumpsUsed == 0 while airborne only happens in the coyote window (it is set to 1 once it ends,
    // and by every real jump / trampoline), so this can't be used to jump twice off one ledge.
    const bool canGroundJump = m_isGrounded || (m_coyoteTimer > 0.0f && m_jumpsUsed == 0);

    if(m_jumpBufferTimer > 0.0f && canGroundJump && !m_isDashing){
        Engine::Get().getAssetManager().playSoundIfIdle(SoundType::SFX_JUMP);
        m_playerAction=PlayerAction::JUMP;
        m_velocityY =-m_jumpVelocity;
        m_jumpCutEligible = true;
        m_wasGrounded =true;
        m_jumpsUsed =1;
        m_jumpBufferTimer = 0.0f;
        m_coyoteTimer = 0.0f;
        m_particleSystem.emitJumpDust(m_player.x, m_player.y + m_player.h - 40.00f);
    }
    else if(m_jumpBufferTimer > 0.0f && m_wallCoyoteTimer > 0.0f && !m_isGrounded && !m_isDashing
            && !wallJumpLocked && !inKnockback && !inRecoil){
        // Wall jump: kick off a real wall (checked in getWallContactDir). Takes priority over the air jump and
        // does not spend it - it actually refills it, so the player always has one air jump left afterwards.
        const int wallSide = m_wallCoyoteDir;                 // -1 wall on the left, +1 on the right
        const float away = (float)-wallSide;
        Engine::Get().getAssetManager().playSoundIfIdle(SoundType::SFX_JUMP);
        m_playerAction = PlayerAction::JUMP;
        m_velocityY = -m_jumpVelocity * WALL_JUMP_VELOCITY_MULT;
        m_velocityX = away * WALL_JUMP_SPEED_X;
        m_wallJumpDir = away;
        m_wallJumpLockTimer = WALL_JUMP_LOCK_S;
        m_isPlayerfacingRight = away > 0.0f;
        m_jumpCutEligible = true;
        m_isDoubleJumping = false;
        m_jumpsUsed = 1;
        m_jumpBufferTimer = 0.0f;
        m_wallCoyoteTimer = 0.0f;
        m_coyoteTimer = 0.0f;
        const float contactX = wallSide < 0 ? m_player.x : m_player.x + m_player.w;
        m_particleSystem.emitBurst(contactX, m_player.y + m_player.h * 0.7f, 6, 80.0f, 220.0f,
                                   0.20f, 0.35f, 36.0f, 220, 220, 220);
    }
    else if(jumpPressed && m_jumpsUsed < m_maxJumps && !m_isDashing){
        // Air jump - body keeps whatever pose it was already in (same idea as
        // attack not touching the base animation); the double-jump sheet is
        // drawn as its own overlay pass in render().
        // (If no air jump is left the press just stays in the buffer for a moment, see above.)
        Engine::Get().getAssetManager().playSoundIfIdle(SoundType::SFX_JUMP);
        m_velocityY = -m_jumpVelocity * 0.85f;
        m_jumpCutEligible = true;
        m_jumpsUsed++;
        m_jumpBufferTimer = 0.0f;
        m_isDoubleJumping = true;
        m_doubleJumpFrame = 0;
        m_particleSystem.emitJumpDust(m_player.x, m_player.y + m_player.h - 40.00f);
    }

    // Slashes work on the ground and in the air. The only restriction: a DOWN slash (the pogo swing) needs the
    // player to be airborne - holding down on the ground just gives a normal sideways slash.
    // Attack buffer: a press made during a swing is queued for ATTACK_BUFFER_S and starts the next swing the
    // moment the current one ends, so mashing slash chains smoothly instead of dropping every other press.
    m_parry.tick(dt);                       // the slash's parry window + the i-frames after a parry

    if(InputDispatcher::getInstance().consumeAttack())      m_attackBufferTimer = ATTACK_BUFFER_S;
    else if(m_attackBufferTimer > 0.0f)                     m_attackBufferTimer = std::max(0.0f, m_attackBufferTimer - dt);

    if(m_attackBufferTimer > 0.0f && !m_isAttacking){
        m_attackBufferTimer = 0.0f;
        m_attackId++;
        m_parry.open();                     // a slash that starts right before an enemy attack lands IS the parry
        // new swing -> new id; enemies take at most one hit per id
        // aim is locked in for the whole swing: up held = upward slash, down held (airborne only) = downward
        // slash (pogo target check), otherwise the slash goes the way the player faces.
        if(InputDispatcher::getInstance().lookUp)                             m_slashDir = SlashDir::UP;
        else if(InputDispatcher::getInstance().lookDown && !m_isGrounded)     m_slashDir = SlashDir::DOWN;
        else                                                                  m_slashDir = SlashDir::SIDE;
        m_isAttacking =true;
    }

    // Variable jump height (jump cancel): while rising from a real jump, letting go of the button multiplies
    // gravity so the jump is cut short smoothly. Pogo / trampoline / fan / recoil never set the flag, so they
    // always keep their full, fixed height.
    float gravityNow = m_gravity;
    if(m_jumpCutEligible){
        if(m_velocityY >= 0.0f)                            m_jumpCutEligible = false;   // apex reached
        else if(!InputDispatcher::getInstance().jump)      gravityNow *= JUMP_CUT_GRAVITY_MULT;
    }

    // ---- power dash ----
    // Shift / RB / dash button. One dash per airtime: m_dashUsed is cleared when grounded or on a pogo.
    const bool dashPressed = InputDispatcher::getInstance().consumeDash();
    if(m_dashCooldown > 0.0f) m_dashCooldown = std::max(0.0f, m_dashCooldown - dt);
    if(m_isDashing && (inKnockback || inRecoil)) endDash();   // got hit / shoved: the dash is cancelled
    if(dashPressed && !m_isDashing && !m_dashUsed && m_dashCooldown <= 0.0f && !inKnockback && !inRecoil){
        m_isDashing = true;
        m_dashUsed = true;
        m_dashFromGround = m_isGrounded;
        m_dashTimer = DASH_DURATION_S;
        m_dashDir = m_isPlayerfacingRight ? 1.0f : -1.0f;
        m_dashTrailTimer = 0.0f;
        m_jumpCutEligible = false;
        m_isDoubleJumping = false;
        m_velocityY = 0.0f;
        m_particleSystem.emitBurst(m_player.x + m_player.w * 0.5f, m_player.y + m_player.h * 0.6f,
                                   8, 100.0f, 260.0f, 0.20f, 0.35f, 36.0f, 230, 240, 255);
        Camera::getInstance().addTrauma(0.10f);
    }

    if(m_isDashing){
        // lunge: constant horizontal speed, no gravity, vertical speed pinned to 0 until the dash finishes
        m_velocityX = m_dashDir * DASH_SPEED;
        m_velocityY = 0.0f;
        m_playerAction = m_dashDir > 0.0f ? PlayerAction::MOVINGRIGHT : PlayerAction::MOVINGLEFT;
        m_player.x += m_velocityX * dt;
        // gravity is off, so a grounded dash presses 1px into the floor each frame: collision snaps it back and
        // keeps m_isGrounded true (otherwise the ground jump / coyote time would be lost mid-dash)
        if(m_dashFromGround) m_player.y += 1.0f;

        m_dashTrailTimer -= dt;
        if(m_dashTrailTimer <= 0.0f){
            m_dashTrailTimer = 0.03f;
            // with the hazard-phasing upgrade the trail turns teal, so you can tell you are untouchable
            const bool phasing = PlayerDetail::getInstance().dashPhasesHazards();
            m_particleSystem.emitBurst(m_player.x + m_player.w * 0.5f - m_dashDir * 30.0f, m_player.y + m_player.h * 0.55f,
                                       phasing ? 3 : 2, 20.0f, 90.0f, 0.15f, 0.30f, 30.0f,
                                       phasing ? 90 : 200, phasing ? 255 : 225, phasing ? 220 : 255);
        }
        m_dashTimer -= dt;
        if(m_dashTimer <= 0.0f) endDash();
    }
    else{
        m_player.x +=m_velocityX * dt;
        m_velocityY+=gravityNow*dt;
        // wall slide: falling while holding toward a real wall caps the fall speed
        if(m_wallDir != 0 && m_velocityY > WALL_SLIDE_SPEED && !wallJumpLocked && !inKnockback && !inRecoil){
            const bool pushingIntoWall = (m_wallDir < 0 && InputDispatcher::getInstance().movingLeft) ||
                                         (m_wallDir > 0 && InputDispatcher::getInstance().movingRight);
            if(pushingIntoWall) m_velocityY = WALL_SLIDE_SPEED;
        }
        m_player.y +=m_velocityY*dt;
    }

    const unsigned int nowTicks = SDL_GetTicks();
    if(InputDispatcher::getInstance().consumeHeal()){
        // A heal request that arrives while beaming, or right after the beam was released, is
        // the release of the beam button - not a tap. Drop it.
        constexpr unsigned int HEAL_AFTER_BEAM_LOCKOUT_MS = 250;
        bool justBeamed = m_isBeaming || (nowTicks - m_lastBeamTime) < HEAL_AFTER_BEAM_LOCKOUT_MS;
        if(!justBeamed && tryHeal(nowTicks)){
            m_particleSystem.emitHealSparkle(m_player.x + m_player.w * 0.5f, m_player.y);
        }
    }

    if(InputDispatcher::getInstance().beaming){
        m_lastBeamTime = nowTicks;
        tryBeam(dt);
    } else {
        m_isBeaming = false;
        m_beamHitBox = {0.0f,0.0f,0.0f,0.0f};
    }


}

void GameState::setLevel(int level) {

    if(m_exactFreeze) endExactFreeze();
    m_parry.clear(); m_parryFx.clear(); m_endSlashAfterFreeze = false;
    m_blocks.clear();
    m_platforms.clear();
    m_grounds.clear();
    m_wallTiles.clear();
    m_levelWalls.clear();
    m_traps.clear();
    m_fruits.clear();
    m_enemies.clear();
    m_bosses.clear();
    m_backgroundElements.clear();
    m_foregroundElements.clear();

    m_levelLoader.loadLevel(level);

    m_checkPoint=m_levelLoader.getCheckPoint();
    m_blocks =m_levelLoader.getBlocks();
    m_levelWalls =m_levelLoader.getLevelWalls();
    m_platforms =m_levelLoader.getPlatforms();
    m_grounds =m_levelLoader.getLevelGrounds();
    m_fruits =m_levelLoader.getFruits();
    m_traps =m_levelLoader.getTraps();
    m_enemies =m_levelLoader.getEnemies();
    m_bosses =m_levelLoader.getBosses();
    m_backgroundElements = m_levelLoader.getBackGroundElements();
    m_foregroundElements = m_levelLoader.getForeGroundElements();
    m_wallCollisionRect=m_levelLoader.getWallCollisionRect();

    m_blockBuilder.init(m_blocks,TILE_SIZE,SCALE);
    m_fruitBuilder.init(m_fruits);
    m_trapBuilder.init(m_traps);
    {   // decor art follows the level set: the level's 'O SET' line, else guessed from the background
        DecorSet set = m_levelLoader.getDecorSet();
        if(set == DecorSet::AUTO){
            switch(AmbienceFx::biomeFromBackground(m_backgroundElements)){
                case AmbienceBiome::BRIGHT_CAVE: set = DecorSet::MOSS_CAVE;  break;
                case AmbienceBiome::STONE_CAVE:  set = DecorSet::STONE_CAVE; break;
                case AmbienceBiome::MEADOWS:     set = DecorSet::PLAINS;     break;
                case AmbienceBiome::SNOWY:       set = DecorSet::PEAK;       break;
                case AmbienceBiome::FOREST:      set = DecorSet::WOODS;      break;
            }
            if(isAlienLevel(level)) set = DecorSet::ALIEN;
        }
        m_decorBuilder.init(m_levelLoader.getDecor(), set);
    }
    m_enemyBuilder.init(m_enemies);
    m_bossBuilder.init(m_bosses);
    m_bossWasAlive = m_bossBuilder.hasLivingBoss();
    PlayerDetail::getInstance().onLevelLoaded(m_level);     // re-arms the last-stand buff, fails the Pisuke quest if you passed his level
    m_interactableBuilder.init(m_levelLoader.getInteractables(), m_level);
    GroundShapeBuilder builder;
    m_wallShape = builder.build(m_grounds,TILE_SIZE,(int)SCALE);
    m_backgroundBuilder.init(m_backgroundElements);
    m_foregroundBuilder.init(m_foregroundElements);
    m_ambientParticles.init(m_renderer, AmbientParticles::themeFromBackground(m_backgroundElements));
    m_lighting.init(m_renderer);
    m_lighting.setLevel(m_levelLoader.getAmbient(), m_levelLoader.getLights());
    {
        const SDL_FRect world = m_levelLoader.getWallCollisionRect();   // the sun travels across the level's width
        m_ambience.init(m_renderer, AmbienceFx::biomeFromBackground(m_backgroundElements),
                        m_levelLoader.getAmbient().darkness, m_levelLoader.getWeatherTokens(), &world);
    }
    // rooms hidden behind darkness (only caves / closed buildings, open areas ignore the H lines)
    m_rooms.init(m_levelLoader.getDarkRooms(), AmbienceFx::biomeFromBackground(m_backgroundElements));
    // what the ground sounds like on this level, and a clean start for the environment beds
    Engine::Get().getAssetManager().setFootstepSound(footstepSoundFor(m_ambience.stepSurface()));
    for(float& g : m_ambientGain) g = 0.0f;
    if(m_levelLoader.hasSpawn()){
        m_respawnX = m_levelLoader.getPlayer().x;
        m_respawnY = m_levelLoader.getPlayer().y;
    }
    // back from the hidden alien branch: stand where the warp is, not at the level's start
    m_spawnOverridden = false;
    m_secretArmed = false;
    {
        float sx = 0.0f, sy = 0.0f;
        if(PlayerDetail::getInstance().takeAlienReturnSpawn(level, sx, sy)){
            m_respawnX = sx; m_respawnY = sy;
            m_spawnOverridden = true;
        }
    }

    buildWallTiles(m_wallTiles, false);
    buildWallTiles(m_newWallTiles, true);
    ArtKit::get().setLevel(m_renderer, level);   // new art of this level, loaded next to the old one

}

// ====================================================================================================
//  boss arena
// ====================================================================================================
void GameState::updateBossArena(float realDt) {
    Camera& cam = Camera::getInstance();
    const SDL_FRect cameraBounds{m_wallCollisionRect.x, m_wallCollisionRect.y,
                                 m_wallCollisionRect.w, m_wallCollisionRect.h + TILE_SIZE * SCALE};
    SDL_FRect arena{0.0f,0.0f,0.0f,0.0f};
    const bool lock = m_bossBuilder.isArenaLocked() && m_bossBuilder.getArena(arena);

    SDL_FRect followBounds = cameraBounds;
    if(!m_bossBuilder.isUpperActive() && !m_bosses.empty() && m_bosses[0].hasArena){
        // the level may be much taller than the arena (Preacher: the upper arena): outside the fight the camera never
        // shows the empty space above the first arena
        // (arenas can be much taller than the screen): the approach camera keeps the bottom screen of the level
        const float top = std::max(cameraBounds.y, cameraBounds.y + cameraBounds.h - cam.getCamera().h);
        followBounds = { cameraBounds.x, top, cameraBounds.w, cameraBounds.y + cameraBounds.h - top };
    }
    if(!lock){
        if(m_arenaLocked){ m_arenaLocked = false; cam.unlock(); }
        m_arenaGate = std::max(0.0f, m_arenaGate - realDt * 2.0f);
        cam.lockCameraOn(m_player.x, m_player.y, m_player.h, m_player.w);
        cam.cameraClamp(m_bossBuilder.isUpperActive() ? cameraBounds : followBounds);
        return;
    }

    if(!m_arenaLocked){
        // the fight just began: the gate shuts behind the player.
        m_arenaLocked = true;
        m_arenaRect = arena;
        m_arenaGate = 0.0f;
        // dying in the fight respawns at the arena entrance (not back at the level start)
        const float floorY = m_wallCollisionRect.y + std::ceil(m_wallCollisionRect.h / (TILE_SIZE * SCALE)) * (TILE_SIZE * SCALE) - TILE_SIZE * SCALE;
        m_respawnX = arena.x + 100.0f;
        m_respawnY = floorY - m_player.h - 4.0f;
    }
    m_arenaGate = std::min(1.0f, m_arenaGate + realDt * 2.5f);

    // --- the player cannot leave the arena ---
    const float wallT = TILE_SIZE * SCALE;
    const float left  = std::max(arena.x, m_wallCollisionRect.x + wallT);
    const float right = std::min(arena.x + arena.w, m_wallCollisionRect.x + m_wallCollisionRect.w - wallT);
    if(m_player.x < left){
        m_player.x = left;
        if(m_velocityX < 0.0f) m_velocityX = 0.0f;
        if(m_isDashing) endDash();
    } else if(m_player.x + m_player.w > right){
        m_player.x = right - m_player.w;
        if(m_velocityX > 0.0f) m_velocityX = 0.0f;
        if(m_isDashing) endDash();
    }

    m_arenaRect = arena;     // follows the arena when the Preacher fight moves up

    // --- Preacher phase 3 climb: the camera follows the player up the ghost pads inside the tall column ---
    SDL_FRect climb;
    if(m_bossBuilder.getClimbBounds(climb)){
        // same lock/glide mechanism as the arena camera, but the target follows the player UP the tall column
        const float vw = cam.getCamera().w, vh = cam.getCamera().h;
        float cx = std::clamp(climb.x + climb.w * 0.5f - vw * 0.5f, cameraBounds.x, std::max(cameraBounds.x, cameraBounds.x + cameraBounds.w - vw));
        float cy = m_player.y + m_player.h * 0.5f - vh * 0.62f;      // player in the lower part: the next pad is visible above
        cy = std::clamp(cy, climb.y, std::max(climb.y, climb.y + climb.h - vh));
        // once the player is above the upper platform the camera must not show anything beneath it
        const float upperFloor = m_bossBuilder.getUpperFloorY();
        if(m_player.y + m_player.h <= upperFloor + 6.0f)
            cy = std::min(cy, upperFloor + TILE_SIZE * SCALE - vh);
        cam.lockTo(cx, cy);
        cam.updateLock(realDt * 2.0f);
        return;
    }

    // --- the camera stops following: it glides onto the arena and stays there ---
    const float viewW = cam.getCamera().w, viewH = cam.getCamera().h;
    float tx = arena.x + arena.w * 0.5f - viewW * 0.5f;
    float ty = arena.y + arena.h * 0.5f - viewH * 0.5f;
    if(arena.h > viewH + 1.0f)       // arena taller than the screen: the camera follows the player up and down inside it
    {
        ty = m_player.y + m_player.h * 0.5f - viewH * 0.55f;
        ty = std::min(ty, arena.y + arena.h - viewH);            // never show anything below the arena's floor / platform
    }
    tx = std::clamp(tx, cameraBounds.x, std::max(cameraBounds.x, cameraBounds.x + cameraBounds.w - viewW));
    ty = std::max(ty, arena.y);                                  // never show the empty space above the arena
    ty = std::clamp(ty, cameraBounds.y, std::max(cameraBounds.y, cameraBounds.y + cameraBounds.h - viewH));
    cam.lockTo(tx, ty);
    cam.updateLock(realDt);
}

void GameState::debugJumpToLevel(int level) {
    if(!GameData::getInstance().isDebugEnabled()) return;      // debug builds / debug option only
    if(m_levelTransitioning) return;
    m_levelTransitioning = true;
    Engine::Get().popOverlayState();          // input overlay
    Engine::Get().popOverlayState();          // HUD
    Engine::Get().popOverlayState();          // DebugState (we are only called while it exists)
    InputDispatcher::getInstance().inputLogClear();
    // test aid: with the Pisuke quest accepted, jumping onto a level that holds a J line makes THAT level Pisuke's (otherwise a jump
    // past his random level would fail the quest, and a jump to another level would show no Pisuke)
    if(PlayerDetail::getInstance().getPisukeQuest() == PisukeQuest::ACCEPTED && pisukeLevelExists(std::clamp(level, 0, LAST_LEVEL)))
        PlayerDetail::getInstance().acceptPisukeQuest(std::clamp(level, 0, LAST_LEVEL));
    Engine::Get().pushOverlayState(std::make_unique<TransitionState>(m_renderer, std::clamp(level, 0, ALIEN_LAST_LEVEL)));
}

// ====================================================================================================
//  the hidden alien branch: the warp (N record)
// ====================================================================================================
void GameState::updateSecretDoors(){
    const auto& doors = m_levelLoader.getSecretDoors();
    if(doors.empty() || m_levelTransitioning || isAlienLevel(m_level)) return;
    const SecretDoor* hit = nullptr;
    for(const SecretDoor& d : doors){
        if(m_player.x < d.x + d.w && m_player.x + m_player.w > d.x && m_player.y < d.y + d.h && m_player.y + m_player.h > d.y){ hit = &d; break; }
    }
    if(!hit){ m_secretArmed = true; return; }
    if(!m_secretArmed) return;                 // we spawned on it (coming back from the branch): step out first

    // go in: remember the spot (standing in the warp) so the way out puts the player back here
    PlayerDetail::getInstance().beginAlienBranch(m_level, hit->x + hit->w * 0.5f - m_player.w * 0.5f, hit->y + hit->h - m_player.h);
    m_levelTransitioning = true;
    Engine::Get().popOverlayState();            // input overlay
    Engine::Get().popOverlayState();            // HUD
    if(GameData::getInstance().isDebugEnabled())
        Engine::Get().popOverlayState();        // DebugState
    InputDispatcher::getInstance().inputLogClear();
    Engine::Get().pushOverlayState(std::make_unique<TransitionState>(m_renderer, ALIEN_FIRST_LEVEL));
}

// An unusual-looking segment of the wall: a slightly off-colour patch with violet hairline cracks and a slow, faint shimmer.
// It brightens when the player is close, so a curious player gets a hint. Pure shapes, no texture.
void GameState::renderSecretDoors(SDL_Renderer* renderer){
    const auto& doors = m_levelLoader.getSecretDoors();
    if(doors.empty() || isAlienLevel(m_level)) return;
    const SDL_FRect cam = Camera::getInstance().getCamera();
    const float t = (float)SDL_GetTicks() * 0.001f;
    SDL_BlendMode prev = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(renderer, &prev);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    for(const SecretDoor& d : doors){
        const float px = d.x - cam.x, py = d.y - cam.y;
        if(px > cam.w + 100.0f || px + d.w < -100.0f || py > cam.h + 100.0f || py + d.h < -100.0f) continue;
        const float dx = (m_player.x + m_player.w * 0.5f) - (d.x + d.w * 0.5f);
        const float dy = (m_player.y + m_player.h * 0.5f) - (d.y + d.h * 0.5f);
        const float near = std::clamp(1.0f - std::sqrt(dx * dx + dy * dy) / 420.0f, 0.0f, 1.0f);
        const float shimmer = 0.5f + 0.5f * std::sin(t * 1.7f + d.x * 0.01f);

        const SDL_FRect r{px, py, d.w, d.h};
        SDL_SetRenderDrawColorFloat(renderer, 0.20f, 0.10f, 0.30f, 0.30f + 0.10f * shimmer + 0.15f * near);   // the off-colour patch
        SDL_RenderFillRect(renderer, &r);
        // brick-like seams, a little too regular for the rest of the wall
        SDL_SetRenderDrawColorFloat(renderer, 0.55f, 0.35f, 0.80f, 0.22f + 0.30f * near);
        for(float yy = d.y + 32.0f; yy < d.y + d.h; yy += 32.0f)
            SDL_RenderLine(renderer, px, yy - cam.y, px + d.w, yy - cam.y);
        // hairline cracks (fixed per door position, so they do not jitter)
        SDL_SetRenderDrawColorFloat(renderer, 0.75f, 0.45f, 1.0f, 0.35f + 0.40f * near + 0.15f * shimmer);
        float cx = px + d.w * 0.5f + std::sin(d.x) * 8.0f, cy = py;
        for(int i = 0; i < 6; ++i){
            const float nx = cx + std::sin(d.x * 0.37f + (float)i * 1.9f) * 14.0f;
            const float ny = cy + d.h / 6.0f;
            SDL_RenderLine(renderer, cx, cy, nx, ny);
            cx = nx; cy = ny;
        }
        SDL_SetRenderDrawColorFloat(renderer, 0.65f, 0.40f, 1.0f, 0.18f + 0.35f * near);                       // outline
        SDL_RenderRect(renderer, &r);
        if(near > 0.15f){                                                                                       // faint violet motes drift up when you are close
            for(int i = 0; i < 4; ++i){
                const float k = std::fmod(t * 0.35f + (float)i * 0.25f, 1.0f);
                const SDL_FRect m{px + d.w * (0.2f + 0.2f * (float)i) + std::sin(t * 2.0f + (float)i) * 4.0f, py + d.h * (1.0f - k) - 3.0f, 4.0f, 4.0f};
                SDL_SetRenderDrawColorFloat(renderer, 0.85f, 0.6f, 1.0f, near * (1.0f - k) * 0.9f);
                SDL_RenderFillRect(renderer, &m);
            }
        }
    }
    SDL_SetRenderDrawBlendMode(renderer, prev);
}

void GameState::resetBossFight() {
    if(m_bosses.empty() && m_bossBuilder.getBosses().empty()) return;      // (no level boss and no angered merchant: nothing to reset)
    const bool wasActive = m_bossBuilder.resetFight();
    if(wasActive) m_enemyBuilder.init(m_enemies);       // minions the boss called vanish with the fight
    if(m_arenaLocked){ m_arenaLocked = false; Camera::getInstance().unlock(); }
    m_arenaGate = 0.0f;
}

// The shopkeeper was a swordswoman all along. Three slashes and the fight starts where he stood (he falls onto the floor like any boss).
void GameState::angerMerchant(const SDL_FRect& body) {
    const BossDef* def = getBossDef(BossType::MERCHANT);
    const float bw = def ? def->w : 60.0f, bh = def ? def->h : 125.0f;
    Boss boss(body.x + body.w * 0.5f - bw * 0.5f, body.y + body.h - bh, BossType::MERCHANT);
    boss.musicPhase1 = "Sound/Music/Boss/merchant_phase1.ogg";      // optional files: a missing one just leaves the level music playing
    boss.musicPhase2 = "Sound/Music/Boss/merchant_phase2.ogg";      // (the Timeless Angel's theme)
    boss.isFacingRight = (m_player.x + m_player.w * 0.5f) > (body.x + body.w * 0.5f);
    m_bossBuilder.spawnBoss(boss);
    m_bossWasAlive = true;
}

// Beating the Merchant: every shop upgrade at its top level, for free. (The shop itself is gone for good: see InteractableBuilder::init.)
void GameState::onMerchantDefeated() {
    PlayerDetail::getInstance().unlockAllUpgrades();
    m_bossBuilder.showMessageCard("ALL UPGRADES UNLOCKED", "The Timeless Angel is no more", "REWARD");
    m_particleSystem.emitBurst(m_player.x + m_player.w * 0.5f, m_player.y + m_player.h * 0.5f, 36, 140.0f, 420.0f, 0.5f, 1.0f, 60.0f, 255, 235, 160);
}

void GameState::flushBossEffects() {
    for(const BossParryEvent& e : m_bossBuilder.consumeParryEvents()){
        // same feedback as an enemy parry; bosses / QTE strikes just hit a bit bigger
        onParrySuccess(e.x, e.y, e.dirX, e.big, e.hasBox ? &e.box : nullptr, e.partial);
    }
    for(const SDL_FPoint& p : m_bossBuilder.consumeDeathEvents())
        m_particleSystem.emitBurst(p.x, p.y, 40, 160.0f, 520.0f, 0.5f, 1.0f, 70.0f, 255, 240, 200);

    for(const BossType t : m_bossBuilder.consumeKilledBosses())
        if(t == BossType::MERCHANT) onMerchantDefeated();

    for(const BossSummonRequest& s : m_bossBuilder.consumeSummons()){
        const EnemyAIConfig* cfg = getEnemyAIConfig(s.type);
        const AttackType atk = cfg ? cfg->attacks[0] : AttackType::NONE;
        m_enemyBuilder.spawn(Enemy(s.x, s.y, s.type, EnemyAction::SEEK, atk,
                                   s.x - 300.0f, s.x + 300.0f, 150.0f,
                                   PathAxis::HORIZONTAL, PathShape::LINE, 0.0f, s.combat));
    }

    // a few seconds after the kill (or right after the player died mid-fight): the level's own music returns
    if(m_bossBuilder.consumeRestoreLevelMusic())
        Engine::Get().getAssetManager().playMusicFile(m_levelLoader.getMusicPath(), m_levelLoader.getMusicGain());

    // last boss down: the exit flag appears with a burst
    const bool alive = m_bossBuilder.hasLivingBoss();
    if(m_bossWasAlive && !alive && !m_bosses.empty())       // (only a level boss opens the exit; the hidden merchant has his own reward)
        m_particleSystem.emitBurst(m_checkPoint.x + m_checkPoint.w * 0.5f, m_checkPoint.y + m_checkPoint.h * 0.6f,
                                   30, 120.0f, 380.0f, 0.5f, 1.0f, 50.0f, 255, 230, 150);
    m_bossWasAlive = alive;
}

// Two glowing energy walls on the arena's left and right edges while the fight is on (they fade in as the gate shuts).
void GameState::renderArenaGates(SDL_Renderer* renderer) {
    if(m_arenaGate <= 0.0f) return;
    const int camX = (int)std::round(Camera::getInstance().getCamera().x);
    const int camY = (int)std::round(Camera::getInstance().getCamera().y);
    const float pulse = 0.78f + 0.22f * std::sin(FrameClock::now() * 0.006f);
    const float a = m_arenaGate * pulse;
    const float top = m_arenaRect.y - (float)camY, h = m_arenaRect.h;
    const float glow = 110.0f;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    for(int side = 0; side < 2; ++side){
        const float edgeX = (side == 0 ? m_arenaRect.x : m_arenaRect.x + m_arenaRect.w) - (float)camX;
        const float dir = side == 0 ? 1.0f : -1.0f;                 // glow spreads into the arena
        const SDL_FColor strong{1.0f, 0.30f, 0.22f, 0.55f * a}, clear{1.0f, 0.30f, 0.22f, 0.0f};
        SDL_Vertex v[4] = {
                {{edgeX, top},                  strong, {0,0}},
                {{edgeX + dir * glow, top},     clear,  {0,0}},
                {{edgeX + dir * glow, top + h}, clear,  {0,0}},
                {{edgeX, top + h},              strong, {0,0}},
        };
        const int idx[6] = {0, 1, 2, 0, 2, 3};
        SDL_RenderGeometry(renderer, nullptr, v, 4, idx, 6);
        SDL_SetRenderDrawColor(renderer, 255, 120, 90, (Uint8)(235.0f * a));
        SDL_FRect line{side == 0 ? edgeX : edgeX - 6.0f, top, 6.0f, h};
        SDL_RenderFillRect(renderer, &line);
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}

void GameState::renderBossName(SDL_Renderer* renderer) {
    const BossHudInfo info = m_bossBuilder.getHudInfo();
    if(!info.active || !m_font) return;
    if(m_bossNameKey != info.name){                      // names are static strings: rebuild only when the boss changes
        if(m_bossNameTexture){ SDL_DestroyTexture(m_bossNameTexture); m_bossNameTexture = nullptr; }
        SDL_Surface* surf = TTF_RenderText_Blended(m_font, info.name, SDL_strlen(info.name), SDL_Color{255, 240, 220, 255});
        if(surf){
            m_bossNameTexture = SDL_CreateTextureFromSurface(renderer, surf);
            m_bossNameW = (float)surf->w; m_bossNameH = (float)surf->h;
            SDL_DestroySurface(surf);
        }
        m_bossNameKey = info.name;
    }
    if(!m_bossNameTexture) return;
    const float scale = 0.75f;
    const float W = Camera::getInstance().getCamera().w;
    SDL_FRect dst{(W - m_bossNameW * scale) * 0.5f, 54.0f, m_bossNameW * scale, m_bossNameH * scale};
    SDL_FRect shadow{dst.x + 2.0f, dst.y + 2.0f, dst.w, dst.h};
    SDL_SetTextureColorMod(m_bossNameTexture, 0, 0, 0);
    SDL_RenderTexture(renderer, m_bossNameTexture, nullptr, &shadow);
    SDL_SetTextureColorMod(m_bossNameTexture, 255, 255, 255);
    SDL_RenderTexture(renderer, m_bossNameTexture, nullptr, &dst);
}

void GameState::buildWallTiles(std::vector<PrecomputedWallTile>& out, bool newAtlas) {
    out.clear();

    for(const auto& level : m_levelWalls)
    {
        int tileSize =(int)(TILE_SIZE*SCALE);
        const int platformWidth = (int)level.w;
        const int platformHeight = (int)level.h;
        int widthTiles = static_cast<int>(std::ceil((float)platformWidth  / (float)tileSize));
        int heightTiles = static_cast<int>(std::ceil((float)platformHeight / (float)tileSize));
        for (int i = 0; i < heightTiles; i++) {
            for (int j = 0; j < widthTiles; j++) {
                SDL_FRect src;
                float x =level.x + (float)j * (TILE_SIZE * SCALE);
                float y =level.y + (float)i* (TILE_SIZE * SCALE);
                bool left = (j == 0);
                bool right = (j == widthTiles - 1);
                bool top = (i == 0);
                bool bottom = (i == heightTiles - 1);
                bool edge =false;
                SpriteValue CurrentSpriteValue;
                SpriteValue CurrentEdgeSpriteValue;
                if(level.spriteType == SpriteType::STONE_BRICK_WALL) {
                    CurrentSpriteValue =SpriteCollection::stoneBrickWall;
                    CurrentEdgeSpriteValue =SpriteCollection::stoneBrickWallEdges;
                }
                else if(level.spriteType == SpriteType::MOSS_WALL) {
                    CurrentSpriteValue =SpriteCollection::mossWall;
                    CurrentEdgeSpriteValue =SpriteCollection::mossWallEdges;
                }
                else if(newAtlas && level.spriteType == SpriteType::WOODEN_SHAFT_WALL) {
                    // only for the new atlas: the old view keeps drawing exactly what it always drew
                    CurrentSpriteValue =SpriteCollection::woodenShaftWall;
                    CurrentEdgeSpriteValue =SpriteCollection::woodenShaftWallEdges;
                }
                if(hasWallAbove(x,y)){
                    top =false;
                }
                if(hasWallBelow(x,y)){
                    bottom =false;
                }
                if(hasWallRight(x,y)){
                    right =false;
                }
                if(hasWallLeft(x,y)){
                    left =false;
                }
                if (top) {
                    if (left) {
                        src = {CurrentEdgeSpriteValue.x,
                               CurrentEdgeSpriteValue.y, TILE_SIZE, TILE_SIZE};
                        edge =true;
                    }
                    else if (right) {
                        src = {CurrentEdgeSpriteValue.x + TILE_SIZE,
                               CurrentEdgeSpriteValue.y, TILE_SIZE, TILE_SIZE};
                        edge =true;
                    }
                    else {
                        src = {CurrentSpriteValue.x + TILE_SIZE,
                               CurrentSpriteValue.y, TILE_SIZE, TILE_SIZE};
                        edge = false;
                    }
                }
                else if (bottom) {
                    if (left) {
                        src = {CurrentEdgeSpriteValue.x,
                               CurrentEdgeSpriteValue.y+TILE_SIZE, TILE_SIZE, TILE_SIZE};
                        edge =true;
                    }
                    else if (right) {
                        src = {CurrentEdgeSpriteValue.x + TILE_SIZE,
                               CurrentEdgeSpriteValue.y+TILE_SIZE, TILE_SIZE, TILE_SIZE};
                        edge= true;
                    }
                    else {
                        src = {CurrentSpriteValue.x + TILE_SIZE,
                               CurrentSpriteValue.y+32.00f, TILE_SIZE, TILE_SIZE};
                        edge =false;
                    }
                } else {
                    edge =false;
                    if (left) src = {CurrentSpriteValue.x,
                                     CurrentEdgeSpriteValue.y+ TILE_SIZE, TILE_SIZE, TILE_SIZE};
                    else if (right)
                        src = {CurrentSpriteValue.x + 32.00f,
                               CurrentEdgeSpriteValue.y+TILE_SIZE, TILE_SIZE, TILE_SIZE};
                    else src = {CurrentSpriteValue.x + TILE_SIZE,
                                CurrentSpriteValue.y+TILE_SIZE, TILE_SIZE, TILE_SIZE};
                }

                // Mirrors the original per-frame draw condition exactly:
                // single-side tiles are drawn flipped, corner tiles drawn
                // plain, and pure-interior tiles (all four flags false) are
                // never drawn at all — so we simply don't cache an entry for them.
                if ((top || bottom || left || right) && !edge) {
                    out.push_back({src, x, y, /*flip=*/true});
                }
                else if ((top || bottom) && (left || right) && edge) {
                    out.push_back({src, x, y, /*flip=*/false});
                }
            }
        }
    }
}

bool GameState::hasWallAbove(float x, float y) {
    float checkX = x;
    float checkY = y - (TILE_SIZE * SCALE);
    for(const auto& wall : m_levelWalls){
        if(checkX >= wall.x&& checkX < wall.x + wall.w &&
           checkY >=wall.y&& checkY<wall.y+wall.h)
            return true;
    }
    return false;
}

bool GameState::hasWallBelow(float x, float y) {
    float checkX = x;
    float checkY = y + (TILE_SIZE * SCALE);
    for(const auto& wall : m_levelWalls){
        if(checkX >= wall.x&& checkX < wall.x + wall.w &&
           checkY >=wall.y&& checkY<wall.y+wall.h)
            return true;
    }
    return false;
}

bool GameState::hasWallRight(float x, float y) {
    float checkX = x+ (TILE_SIZE * SCALE);
    float checkY = y;
    for(const auto& wall : m_levelWalls){
        if(checkX >= wall.x&& checkX < wall.x + wall.w &&
           checkY >=wall.y&& checkY<wall.y+wall.h)
            return true;
    }
    return false;
}

bool GameState::hasWallLeft(float x, float y) {
    float checkX = x- (TILE_SIZE * SCALE);
    float checkY = y;
    for(const auto& wall : m_levelWalls){
        if(checkX >= wall.x&& checkX < wall.x + wall.w &&
           checkY >=wall.y&& checkY<wall.y+wall.h)
            return true;
    }
    return false;
}

bool GameState::isBlinkFrame() const {
    unsigned int elapsed = FrameClock::now() - PlayerDetail::getInstance().getLastHitTime();
    return (elapsed / m_blinkTimer) % 2 == 0;
}

bool SDLCALL GameState::HandleBackgroundEvents(void *userdata, SDL_Event *event) {
    auto* gameState = static_cast<GameState*>(userdata);
    if (event->type == SDL_EVENT_WILL_ENTER_BACKGROUND && !GameData::getInstance().isPaused()) {
        InputDispatcher::getInstance().setInputReleased(true);
        InputDispatcher::getInstance().inputLogClear();
        GameData::getInstance().setPaused(true);
        gameState->m_transitioning = true;
        Engine::Get().popOverlayState();
        Engine::Get().popOverlayState();
        if(GameData::getInstance().isDebugEnabled())
            Engine::Get().popOverlayState();
        Engine::Get().pushState(std::make_unique<PauseState>(gameState->m_renderer,gameState));
        return true;

    }
    else if (event->type == SDL_EVENT_DID_ENTER_BACKGROUND) {

    }
    else if (event->type == SDL_EVENT_WILL_ENTER_FOREGROUND){

    }
    return true;
}