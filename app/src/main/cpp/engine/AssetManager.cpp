//
// Created by LENOVO on 23-07-2026.
//
#include <algorithm>
#include "AssetManager.h"
#include <cmath>
#include <SDL3_image/SDL_image.h>
SDL_Texture* AssetManager::getTexture(TextureType type){

    if(m_textureTable[(unsigned int)type]) {
        return m_textureTable[(unsigned int) type];
    }
    LOGI("the type that failed : %d",(int)type);
    return nullptr;
}

MIX_Audio *AssetManager::getSound(SoundType type){
    if(m_soundTable[(unsigned int)type]) {
        return m_soundTable[(unsigned int) type];
    }
    LOGI("the type that failed : %d",(int)type);
    return nullptr;
}

TTF_Font *AssetManager::getFont(std::string fontName){
    //TODO implement getFont
    return nullptr;
}

void AssetManager::loadTexture(TextureType type, const std::string_view& filepath){
    if(type >=TextureType::COUNT){
        LOGI("out of bound");
        return;
    }
    SDL_IOStream* ioStream =SDL_IOFromFile(filepath.data(),"rb");
    SDL_Surface* surface = IMG_Load_IO(ioStream, false);
    m_textureTable[(unsigned int)type] = SDL_CreateTextureFromSurface(m_renderer,surface);
    SDL_CloseIO(ioStream);
    SDL_DestroySurface(surface);
    if(m_textureTable[(unsigned int)type] == nullptr)
    {
        LOGI("failed to load texture:%s",filepath.data());
    }

}

void AssetManager::loadSound(SoundType type, const std::string_view &filepath) {
    if(type >=SoundType::COUNT){
        LOGI("out of bound");
        return;
    }
    if(!m_mixer){
        LOGI("loadSound called before the mixer exists");
        return;
    }
    SDL_IOStream* ioStream =SDL_IOFromFile(filepath.data(),"rb");
    if(!ioStream){
        LOGI("failed to open sound:%s (%s)",filepath.data(),SDL_GetError());
        return;
    }
    // Short SFX are decoded once at load time so playing them costs nothing per call (the old
    // code decoded the file again on every play). Music stays compressed in RAM - it is big.
    // closeio=true: SDL_mixer closes the stream itself, on success and on failure.
    const bool predecode = (type != SoundType::MUSIC_BACKGROUND);
    m_soundTable[(unsigned int)type] = MIX_LoadAudio_IO(m_mixer,ioStream,predecode,true);
    if(!m_soundTable[(unsigned int)type]){
        LOGI("failed to load sound:%s (%s)",filepath.data(),SDL_GetError());
    }
}

// Listener is the player; SDL_mixer's listener is fixed at (0,0,0) and works in "units", not
// pixels - a source 800px away would otherwise be 800 units away and basically silent.
static constexpr float SFX_PIXELS_PER_UNIT = 200.0f;

void AssetManager::setTrackWorldPosition(MIX_Track* track,float listenerX,float listenerY,float srcX,float srcY){
    MIX_Point3D position{
            (srcX - listenerX) / SFX_PIXELS_PER_UNIT,
            -(srcY - listenerY) / SFX_PIXELS_PER_UNIT,   // screen Y grows down, mixer Y grows up
            0.0f
    };
    MIX_SetTrack3DPosition(track,&position);
}

MIX_Track* AssetManager::acquireSfxTrack() {
    if(!m_mixer) return nullptr;
    for(auto& track : m_sfxPool){
        if(!track){
            track = MIX_CreateTrack(m_mixer);   // created lazily, once, then reused forever
            if(!track){
                LOGI("MIX_CreateTrack failed:%s",SDL_GetError());
                return nullptr;
            }
            return track;
        }
        if(!MIX_TrackPlaying(track)){
            MIX_SetTrackFrequencyRatio(track, 1.0f);   // a pooled track may still carry the pitch of a playSoundPitched()
            return track;
        }
    }
    return nullptr;   // all voices busy - drop this sound
}

// Every one-shot SFX (player, enemies, UI, beam...) goes through here so the SFX slider applies to all of them.
// Master volume is applied separately on the mixer; music has its own slider.
static inline float sfxGain(float gain) {
    return gain * GameData::getInstance().getSFXAudioScale();
}

void AssetManager::playSound(SoundType type) {
    if(type >=SoundType::COUNT || !m_soundTable[(unsigned int)type]) return;
    MIX_Track* track = acquireSfxTrack();
    if(!track) return;
    MIX_SetTrackAudio(track, m_soundTable[(unsigned int)type]);
    MIX_SetTrack3DPosition(track,nullptr);   // pooled track may still be positional from last use
    MIX_SetTrackGain(track,sfxGain(1.0f));
    MIX_PlayTrack(track,0);                  // options is an SDL_PropertiesID: 0 = none (was `true` = bogus ID 1)
}

void AssetManager::playSoundPitched(SoundType type, float gain, float pitch) {
    if(type == SoundType::SFX_PARRY && (type >= SoundType::COUNT || !m_soundTable[(unsigned int)type]))
        type = SoundType::SFX_ATTACK_SLASH_COLLISION;          // no Parry.wav shipped: reuse the slash clink
    if(type >=SoundType::COUNT || !m_soundTable[(unsigned int)type]) return;
    MIX_Track* track = acquireSfxTrack();
    if(!track) return;
    MIX_SetTrackAudio(track, m_soundTable[(unsigned int)type]);
    MIX_SetTrack3DPosition(track,nullptr);
    MIX_SetTrackGain(track,sfxGain(gain));
    MIX_SetTrackFrequencyRatio(track, std::clamp(pitch, 0.5f, 2.0f));
    MIX_PlayTrack(track,0);
}

void AssetManager::playSoundAt(float listenerX, float listenerY, float srcX, float srcY, SoundType type, float gain) {
    if(type >=SoundType::COUNT || !m_soundTable[(unsigned int)type]) return;
    MIX_Track* track = acquireSfxTrack();
    if(!track) return;
    MIX_SetTrackAudio(track, m_soundTable[(unsigned int)type]);
    setTrackWorldPosition(track,listenerX,listenerY,srcX,srcY);
    MIX_SetTrackGain(track,sfxGain(gain));
    MIX_PlayTrack(track,0);
}

unsigned int AssetManager::getSoundDurationMs(SoundType type) {
    if(type >=SoundType::COUNT || !m_soundTable[(unsigned int)type]) return 0;
    MIX_Audio* audio = m_soundTable[(unsigned int)type];
    Sint64 frames = MIX_GetAudioDuration(audio);
    if(frames < 0) return 0;   // MIX_DURATION_UNKNOWN / infinite
    Sint64 ms = MIX_AudioFramesToMS(audio,frames);
    return ms > 0 ? (unsigned int)ms : 0;
}

bool AssetManager::playSoundIfIdle(SoundType type,float gain) {
    if(!m_mixer || type >=SoundType::COUNT) return false;
    MIX_Audio* audio = m_soundTable[(unsigned int)type];
    if(!audio) return false;

    MIX_Track*& track = m_idleTracks[(unsigned int)type];
    if(!track){
        track = MIX_CreateTrack(m_mixer);
        if(!track){
            LOGI("MIX_CreateTrack failed:%s",SDL_GetError());
            return false;
        }
    }
    else if(MIX_TrackPlaying(track)){
        return false;   // previous clip still playing - let it finish, don't restart/overlap
    }

    MIX_SetTrackAudio(track,audio);
    MIX_SetTrack3DPosition(track,nullptr);
    MIX_SetTrackGain(track,sfxGain(gain));
    return MIX_PlayTrack(track,0);
}

// ---- environment beds -------------------------------------------------------------------------------
static const char* const AMBIENT_LOOP_FILES[(int)AmbientLoop::COUNT] = {
        "Sound/Ambient_Environment/rain_light_loop_01.ogg",
        "Sound/Ambient_Environment/wind_light_loop_01.ogg",
};

void AssetManager::setAmbientLoop(AmbientLoop id,float gain) {
    const int i = (int)id;
    if(!m_mixer || i < 0 || i >= AMBIENT_LOOP_COUNT) return;

    if(gain < 0.003f){
        // silent: stop the stream so it costs nothing (the caller fades the gain down first, so this is inaudible)
        if(m_ambientPlaying[i] && m_ambientTrack[i]) MIX_StopTrack(m_ambientTrack[i],0);
        m_ambientPlaying[i] = false;
        m_ambientGain[i] = 0.0f;
        return;
    }
    if(m_ambientFailed[i]) return;

    if(!m_ambientAudio[i]){
        SDL_IOStream* io = SDL_IOFromFile(AMBIENT_LOOP_FILES[i],"rb");
        if(io) m_ambientAudio[i] = MIX_LoadAudio_IO(m_mixer,io,false,true);   // streamed: a 30 s loop stays compressed
        if(!m_ambientAudio[i]){
            LOGI("failed to load ambient loop:%s (%s)",AMBIENT_LOOP_FILES[i],SDL_GetError());
            m_ambientFailed[i] = true;
            return;
        }
    }
    if(!m_ambientTrack[i]){
        m_ambientTrack[i] = MIX_CreateTrack(m_mixer);
        if(!m_ambientTrack[i]){
            LOGI("MIX_CreateTrack failed:%s",SDL_GetError());
            m_ambientFailed[i] = true;
            return;
        }
    }

    MIX_Track* track = m_ambientTrack[i];
    const float target = gain * GameData::getInstance().getSFXAudioScale();
    if(!m_ambientPlaying[i] || !MIX_TrackPlaying(track)){
        MIX_SetTrackAudio(track,m_ambientAudio[i]);
        MIX_SetTrack3DPosition(track,nullptr);
        MIX_SetTrackLoops(track,-1);
        MIX_SetTrackGain(track,target);
        m_ambientPlaying[i] = MIX_PlayTrack(track,0);
        m_ambientGain[i] = target;
        return;
    }
    if(std::fabs(target - m_ambientGain[i]) > 0.002f){   // also follows the SFX slider while the bed is playing
        MIX_SetTrackGain(track,target);
        m_ambientGain[i] = target;
    }
}

void AssetManager::stopAmbientLoops() {
    for(int i = 0; i < AMBIENT_LOOP_COUNT; ++i){
        if(m_ambientPlaying[i] && m_ambientTrack[i]) MIX_StopTrack(m_ambientTrack[i],0);
        m_ambientPlaying[i] = false;
        m_ambientGain[i] = 0.0f;
    }
}

void AssetManager::setFootstepSound(SoundType type) {
    switch(type){
        case SoundType::SFX_FOOTSTEPS:
        case SoundType::SFX_FOOTSTEP_GRASS:
        case SoundType::SFX_FOOTSTEP_LEAVES:
        case SoundType::SFX_FOOTSTEP_SNOW:
            break;
        default:
            type = SoundType::SFX_FOOTSTEPS;
    }
    if(!m_soundTable[(unsigned int)type]) type = SoundType::SFX_FOOTSTEPS;   // file missing -> concrete
    m_footstepSound = type;
}

void AssetManager::setPitchRatio(float ratio) {
    if(!m_mixer) return;
    if(ratio < 0.25f) ratio = 0.25f;
    if(ratio > 2.0f)  ratio = 2.0f;
    MIX_SetMixerFrequencyRatio(m_mixer, ratio);
}

void AssetManager::setHearingDamage(float muffle) { m_hearingFx.setMuffle(muffle); }

void AssetManager::setHeartbeat(float level) { m_hearingFx.setHeartbeat(level); }

void AssetManager::playBoom(float strength) { m_hearingFx.playBoom(strength); }

void SDLCALL AssetManager::postMixThunk(void* userdata, MIX_Mixer*, const SDL_AudioSpec* spec, float* pcm, int samples) {
    static_cast<AssetManager*>(userdata)->postMix(spec, pcm, samples);
}

void AssetManager::postMix(const SDL_AudioSpec* spec, float* pcm, int samples) {
    m_hearingFx.process(pcm, samples, spec->channels, spec->freq);
}

void AssetManager::playMusic(SoundType type) {
    if(type >=SoundType::COUNT || !m_soundTable[(unsigned int)type] || !m_mixer) return;
    if(!m_musicTrack){
        m_musicTrack = MIX_CreateTrack(m_mixer);
        if(!m_musicTrack){
            LOGI("MIX_CreateTrack failed:%s",SDL_GetError());
            return;
        }
    }
    MIX_StopTrack(m_musicTrack,0);   // replace whatever music was playing
    MIX_SetTrackAudio(m_musicTrack, m_soundTable[(unsigned int)type]);
    MIX_SetTrack3DPosition(m_musicTrack,nullptr);
    MIX_SetTrackGain(m_musicTrack,GameData::getInstance().getMusicAudioScale());
    MIX_SetTrackLoops(m_musicTrack,-1);
    MIX_PlayTrack(m_musicTrack,0);
}

void AssetManager::playMusicAt(float listenerX, float listenerY, float srcX, float srcY, SoundType type) {
    playMusic(type);
    if(m_musicTrack) setTrackWorldPosition(m_musicTrack,listenerX,listenerY,srcX,srcY);
}

namespace {
    constexpr const char* MENU_MUSIC_PATH = "Sound/Ambient_Music/Ambient 2.ogg";
}

void AssetManager::playMusicFile(const std::string& path,float baseGain) {
    if(!m_mixer) return;
    if(path.empty()){ stopMusic(); return; }
    if(!tryPlayMusicFile(path,baseGain)) stopMusic();   // missing file = silence (level / menu music)
}

bool AssetManager::tryPlayMusicFile(const std::string& path,float baseGain) {
    if(!m_mixer || path.empty()) return false;

    // same file already playing: leave it alone (only refresh the trim in case it changed)
    if(m_musicFileAudio && path == m_musicFilePath && m_musicTrack && MIX_TrackPlaying(m_musicTrack)){
        m_musicBaseGain = baseGain;
        MIX_SetTrackGain(m_musicTrack,GameData::getInstance().getMusicAudioScale() * m_musicBaseGain);
        return true;
    }

    SDL_IOStream* io = SDL_IOFromFile(path.c_str(),"rb");
    if(!io){
        LOGI("no music file:%s (%s)",path.c_str(),SDL_GetError());
        return false;
    }
    // predecode=false: stream it, music is big. closeio=true: SDL_mixer closes the stream with the audio.
    MIX_Audio* audio = MIX_LoadAudio_IO(m_mixer,io,false,true);
    if(!audio){
        LOGI("failed to load music:%s (%s)",path.c_str(),SDL_GetError());
        return false;
    }
    if(!m_musicTrack){
        m_musicTrack = MIX_CreateTrack(m_mixer);
        if(!m_musicTrack){
            LOGI("MIX_CreateTrack failed:%s",SDL_GetError());
            MIX_DestroyAudio(audio);
            return false;
        }
    }
    MIX_StopTrack(m_musicTrack,0);
    MIX_SetTrackAudio(m_musicTrack,audio);
    if(m_musicFileAudio) MIX_DestroyAudio(m_musicFileAudio);   // old file is no longer on the track
    m_musicFileAudio = audio;
    m_musicFilePath = path;
    m_musicBaseGain = baseGain;
    MIX_SetTrack3DPosition(m_musicTrack,nullptr);
    MIX_SetTrackGain(m_musicTrack,GameData::getInstance().getMusicAudioScale() * m_musicBaseGain);
    MIX_SetTrackLoops(m_musicTrack,-1);
    MIX_PlayTrack(m_musicTrack,0);
    return true;
}

void AssetManager::fadeOutMusic(unsigned int ms) {
    if(!m_musicTrack) return;
    if(ms == 0){ stopMusic(); return; }
    MIX_StopTrack(m_musicTrack,MIX_TrackMSToFrames(m_musicTrack,(Sint64)ms));
    m_musicFilePath.clear();   // so the same file can be started again from the top once it has faded
}

void AssetManager::playMenuMusic() {
    playMusicFile(MENU_MUSIC_PATH);
}

void AssetManager::stopMusic() {
    if(m_musicTrack) MIX_StopTrack(m_musicTrack,0);
    m_musicFilePath.clear();
}

void AssetManager::setMusicScale(float scale) {
    if(m_musicTrack) MIX_SetTrackGain(m_musicTrack,scale * m_musicBaseGain);
}

AssetManager::~AssetManager()
{
    for(const auto& texture:m_textureTable){
        SDL_DestroyTexture(texture);
    }
    LOGI("all texture destroyed");
    for(auto& audio:m_soundTable){
        if(audio) MIX_DestroyAudio(audio);
        audio = nullptr;
    }
    if(m_musicFileAudio){ MIX_DestroyAudio(m_musicFileAudio); m_musicFileAudio = nullptr; }
    for(auto& audio:m_ambientAudio){
        if(audio) MIX_DestroyAudio(audio);
        audio = nullptr;
    }

}

void AssetManager::init(SDL_Renderer *renderer,MIX_Mixer* mixer) {

    if(!renderer) {
        LOGI("(AssetManger)render is null");
        return;
    }
    if(!mixer){
        LOGI("(AssetManger)render is null");
        return;
    }

    m_mixer =mixer;
    MIX_SetPostMixCallback(m_mixer, &AssetManager::postMixThunk, this);   // hearing-damage filter lives here
    m_renderer =renderer;
    loadTexture(TextureType::YELLOW_SKIN,"sheets/DinoSprites - tard.png");
    loadTexture(TextureType::BLUE_SKIN,"sheets/DinoSprites - doux.png");
    loadTexture(TextureType::RED_SKIN,"sheets/DinoSprites - mort.png");
    loadTexture(TextureType::GREEN_SKIN,"sheets/DinoSprites - vita.png");
    loadTexture(TextureType::TILESET_SPRITE,"Platforms/Terrain.png");
    loadTexture(TextureType::DECOR_SHEET,"Decor/decor_sheet.png");
    loadTexture(TextureType::BG_SKY,"Background/orig.png");
    loadTexture(TextureType::BG_CONFETTI,"misc/bg.png");
    loadTexture(TextureType::BG_CONFETTI_ANIMATED,"menu-animate.png");
    loadTexture(TextureType::EDIT_MENU_TILE,"menu/editMenu.png");
    loadTexture(TextureType::EDIT_NAME_TILE,"menu/nameTile.png");
    loadTexture(TextureType::EDIT_PREVIEW_TILE,"menu/previewTile.png");
    loadTexture(TextureType::EDIT_SKIN_TILE,"menu/skinTile.png");
    loadTexture(TextureType::EDIT_LEFT_CHEVRON,"menu/Chevron-Arrow-Left.png");
    loadTexture(TextureType::BUTTON_JUMP_BUTTON,"button/jump_button.png");
    loadTexture(TextureType::BUTTON_LEFT_BUTTON,"button/left_button.png");
    loadTexture(TextureType::BUTTON_RIGHT_BUTTON,"button/right_button.png");
    loadTexture(TextureType::BUTTON_UP_BUTTON,"button/up_button.png");
    loadTexture(TextureType::BUTTON_DOWN_BUTTON,"button/down_button.png");
    loadTexture(TextureType::BUTTON_SLASH_BUTTON,"button/slash_button.png");
    loadTexture(TextureType::BUTTON_MAGIC_BUTTON,"button/magic_button.png");
    loadTexture(TextureType::JOYSTICK_JOYSTICK_OUTERRING,"joystick/Joystick.png");
    loadTexture(TextureType::JOYSTICK_JOYSTICK_HANDLE,"joystick/SmallHandleFilledGrey.png");
    loadTexture(TextureType::MENU_BUTTONS,"button/buttons.png");
    loadTexture(TextureType::OPTION_MENU_TILE, "menu/optionMenu.png");
    loadTexture(TextureType::MENU_OPTION_BLOCK_TILE, "menu/menutile.png");
    loadTexture(TextureType::MENU_SLIDEBAR,"menu/slidebar.png");
    loadTexture(TextureType::MENU_SLIDER,"menu/slider.png");
    loadTexture(TextureType::MENU_RADIO_BUTTON,"menu/radioButton.png");
    loadTexture(TextureType::DUST_PARTICLE,"Particles/Dust Particle.png");
    loadTexture(TextureType::FRUIT_BANANA,"Fruits/Bananas.png");
    loadTexture(TextureType::FRUIT_APPLE,"Fruits/Apple.png");
    loadTexture(TextureType::FRUIT_ORANGE,"Fruits/Orange.png");
    loadTexture(TextureType::FRUIT_STRAWBERRY,"Fruits/Strawberry.png");
    loadTexture(TextureType::FRUIT_COLLECTED,"Fruits/Collected.png");
    loadTexture(TextureType::TRAP_FALLING_PLATFORM_OFF,"Traps/Falling Platforms/Off.png");
    loadTexture(TextureType::TRAP_FALLING_PLATFORM_ON,"Traps/Falling Platforms/On (32x10).png");
    loadTexture(TextureType::TRAP_FAN_OFF,"Traps/Fan/Off.png");
    loadTexture(TextureType::TRAP_FAN_ON,"Traps/Fan/On (24x8).png");
    loadTexture(TextureType::TRAP_FIRE_HIT,"Traps/Fire/Hit (16x32).png");
    loadTexture(TextureType::TRAP_FIRE_OFF,"Traps/Fire/Off.png");
    loadTexture(TextureType::TRAP_FIRE_ON,"Traps/Fire/On (16x32).png");
    loadTexture(TextureType::TRAP_PLATFORM_BROWN_OFF,"Traps/Platforms/Brown Off.png");
    loadTexture(TextureType::TRAP_PLATFORM_BROWN_ON,"Traps/Platforms/Brown On (32x8).png");
    loadTexture(TextureType::TRAP_PLATFORM_CHAIN,"Traps/Platforms/Chain.png");
    loadTexture(TextureType::TRAP_PLATFORM_GREY_OFF,"Traps/Platforms/Grey Off.png");
    loadTexture(TextureType::TRAP_PLATFORM_GREY_ON,"Traps/Platforms/Grey On (32x8).png");
    loadTexture(TextureType::TRAP_ROCK_HEAD_BLINK,"Traps/Rock Head/Blink (42x42).png");
    loadTexture(TextureType::TRAP_ROCK_HEAD_HIT_BOTTOM,"Traps/Rock Head/Bottom Hit (42x42).png");
    loadTexture(TextureType::TRAP_ROCK_HEAD_HIT_LEFT,"Traps/Rock Head/Left Hit (42x42).png");
    loadTexture(TextureType::TRAP_ROCK_HEAD_HIT_RIGHT,"Traps/Rock Head/Right Hit (42x42).png");
    loadTexture(TextureType::TRAP_ROCK_HEAD_HIT_TOP,"Traps/Rock Head/Top Hit (42x42).png");
    loadTexture(TextureType::TRAP_SPIKE_HEAD_BLINK,"Traps/Spike Head/Blink (54x52).png");
    loadTexture(TextureType::TRAP_SPIKE_HEAD_HIT_BOTTOM, "Traps/Spike Head/Bottom Hit (54x52).png");
    loadTexture(TextureType::TRAP_SPIKE_HEAD_HIT_LEFT,"Traps/Spike Head/Left Hit (54x52).png");
    loadTexture(TextureType::TRAP_SPIKE_HEAD_HIT_RIGHT,"Traps/Spike Head/Right Hit (54x52).png");
    loadTexture(TextureType::TRAP_SPIKE_HEAD_HIT_TOP,"Traps/Spike Head/Top Hit (54x52).png");
    loadTexture(TextureType::TRAP_SPIKE_BALL_CHAIN,"Traps/Spiked Ball/Chain.png");
    loadTexture(TextureType::TRAP_SPIKE_BALL,"Traps/Spiked Ball/Spiked Ball.png");
    loadTexture(TextureType::TRAP_SAW_CHAIN,"Traps/Saw/Chain.png");
    loadTexture(TextureType::TRAP_SAW_OFF,"Traps/Saw/Off.png");
    loadTexture(TextureType::TRAP_SAW_ON,"Traps/Saw/On (38x38).png");
    loadTexture(TextureType::TRAP_SPIKE,"Traps/Spikes/Idle.png");
    loadTexture(TextureType::TRAP_TRAMPOLINE,"Traps/Trampoline/Idle.png");
    loadTexture(TextureType::TRAP_TRAMPOLINE_TRIGGER,"Traps/Trampoline/Jump (28x28).png");
    loadTexture(TextureType::HUD_HEALTH_HEART,"HUD/heart-health.png");
    loadTexture(TextureType::CHECKPOINT_FLAG_IDLE,"CheckPoint/Checkpoint (Flag Idle)(64x64).png");
    loadTexture(TextureType::CHECKPOINT_FLAG_OUT,"CheckPoint/Checkpoint (Flag Out) (64x64).png");
    loadTexture(TextureType::CHECKPOINT_FLAG_NO,"CheckPoint/Checkpoint (No Flag).png");
    loadTexture(TextureType::TRANSITION,"misc/Transition.png");
    loadTexture(TextureType::BG_GREENERY_SKY,"Background/Greenery/greenery_sky.png");
    loadTexture(TextureType::BG_GREENERY_MOUNTAINS,"Background/Greenery/greenery_mountains.png");
    loadTexture(TextureType::BG_GREENERY_TREES,"Background/Greenery/greenery_trees.png");
    loadTexture(TextureType::FG_GREENERY_NEAR_GRASS,"ForeGround/Greenery/greenery_neargrass.png");
    loadTexture(TextureType::FG_GREENERY_NEAR_OBJECT,"ForeGround/Greenery/greenery_nearobjects.png");
    loadTexture(TextureType::BG_MEADOWS_SKY,"Background/Meadows/meadows_sky.png");
    loadTexture(TextureType::BG_MEADOWS_CLOUDS,"Background/Meadows/meadows_cloud.png");
    loadTexture(TextureType::BG_MEADOWS_FAR_PLAIN,"Background/Meadows/meadows_farplain.png");
    loadTexture(TextureType::BG_MEADOWS_FLOWER_FIELD,"Background/Meadows/meadows_flowerfield.png");
    loadTexture(TextureType::FG_MEADOW_NEAR_FLOWERS,"ForeGround/Meadows/meadows_foreground.png");
    loadTexture(TextureType::BG_CAVE_SKY,"Background/Cave/cave_sky.png");
    loadTexture(TextureType::BG_CAVE_FAR_LIGHT1,"Background/Cave/far_light1.png");
    loadTexture(TextureType::BG_CAVE_FAR_LIGHT2,"Background/Cave/far_light2.png");
    loadTexture(TextureType::BG_CAVE_FAR_LIGHT3,"Background/Cave/far_light3.png");
    loadTexture(TextureType::BG_CAVE_FAR_OBJECT1,"Background/Cave/far_object1.png");
    loadTexture(TextureType::BG_CAVE_FAR_OBJECT2,"Background/Cave/far_object2.png");
    loadTexture(TextureType::BG_CAVE_FAR_OBJECT3,"Background/Cave/far_object3.png");
    loadTexture(TextureType::BG_CAVE_FAR_OBJECT4,"Background/Cave/far_object4.png");
    loadTexture(TextureType::BG_CAVE_FAR_OBJECT5,"Background/Cave/far_object5.png");
    loadTexture(TextureType::FG_CAVE_NEAR_OBJECT,"ForeGround/Cave/near_object.png");
    loadTexture(TextureType::BG_SNOWY_SKY,"Background/Snowy_terrain/Snowy_Sky.png");
    loadTexture(TextureType::BG_SNOWY_MOUNTAIN,"Background/Snowy_terrain/Snowy_Mountain.png");
    loadTexture(TextureType::BG_SNOWY_FAR_RIDGE3,"Background/Snowy_terrain/Snowy_FarRidge3.png");
    loadTexture(TextureType::BG_SNOWY_FAR_RIDGE2,"Background/Snowy_terrain/Snowy_FarRidge2.png");
    loadTexture(TextureType::BG_SNOWY_FAR_RIDGE1,"Background/Snowy_terrain/Snowy_FarRidge1.png");
    loadTexture(TextureType::BG_SNOWY_FAR_OBJECT4,"Background/Snowy_terrain/Snowy_FarObject4.png");
    loadTexture(TextureType::BG_SNOWY_FAR_OBJECT3,"Background/Snowy_terrain/Snowy_FarObject3.png");
    loadTexture(TextureType::BG_SNOWY_FAR_OBJECT2,"Background/Snowy_terrain/Snowy_FarObject2.png");
    loadTexture(TextureType::BG_SNOWY_FAR_OBJECT1,"Background/Snowy_terrain/Snowy_FarObject1.png");
    loadTexture(TextureType::BG_SUNFLOWER_SKY,"Background/Sunflower_Field/Sunflower_Sky.png");
    loadTexture(TextureType::BG_SUNFLOWER_CLOUDS,"Background/Sunflower_Field/Sunflower_Clouds.png");
    loadTexture(TextureType::BG_SUNFLOWER_FAR_OBJECT3,"Background/Sunflower_Field/Sunflower_FarObject3.png");
    loadTexture(TextureType::BG_SUNFLOWER_FAR_OBJECT2,"Background/Sunflower_Field/Sunflower_FarObject2.png");
    loadTexture(TextureType::BG_SUNFLOWER_FAR_OBJECT1,"Background/Sunflower_Field/Sunflower_FarObjects1.png");
    loadTexture(TextureType::BG_SUNFLOWER_FAR_RIDGE,"Background/Sunflower_Field/Sunflower_FarRidge.png");
    loadTexture(TextureType::FG_SUNFLOWER_NEAR_OBJECT,"ForeGround/Sunflower_Field/Sunflower_NearObject.png");

    loadTexture(TextureType::PLAYER_DOUBLE_JUMP, "Skill/broken_wings.png");
    loadTexture(TextureType::ATTACK_PLAYER_SLASH,"Attacks/slash.png");
    loadTexture(TextureType::ATTACK_PLAYER_BEAM,"Attacks/beam_sprite.png");
    loadTexture(TextureType::FX_SPARK_ENEMY,    "Attacks/hit_spark_enemy.png");     // hit effects (optional: generated fallback if missing)
    loadTexture(TextureType::FX_SPARK_FINISHER, "Attacks/hit_spark_finisher.png");
    loadTexture(TextureType::FX_SPARK_WALL,     "Attacks/hit_spark_wall.png");
    loadTexture(TextureType::FX_SPARK_OBJECT,   "Attacks/hit_spark_object.png");
    loadTexture(TextureType::FX_THRUST_1,       "Attacks/hit_thrust_1.png");
    loadTexture(TextureType::FX_THRUST_2,       "Attacks/hit_thrust_2.png");

    loadTexture(TextureType::ENEMY_SPIDER_CHILD_IDLE,   "Enemy/spider_child/spider_child_idle.png");
    loadTexture(TextureType::ENEMY_SPIDER_CHILD_PATROL, "Enemy/spider_child/spider_child_walk.png");
    loadTexture(TextureType::ENEMY_SPIDER_CHILD_SEEK,   "Enemy/spider_child/spider_child_walk.png");
    loadTexture(TextureType::ENEMY_SPIDER_CHILD_ATTACK1,"Enemy/spider_child/spider_child_shoot.png");
    loadTexture(TextureType::ENEMY_SPIDER_CHILD_ATTACK2,"Enemy/spider_child/spider_child_bite.png");

    loadTexture(TextureType::ENEMY_SINNERS_CHILD_PATROL,"Enemy/sinner_child/sinner_child_patrol.png");
    loadTexture(TextureType::ENEMY_SINNERS_CHILD_SEEK,"Enemy/sinner_child/sinner_child_seek.png");
    loadTexture(TextureType::ENEMY_SINNERS_CHILD_DEAD,"Enemy/sinner_child/sinner_child_death.png");

    // enemy sheets
    loadTexture(TextureType::ENEMY_MOSS_BAT_PATROL, "Enemy/moss_bat/moss_bat_patrol.png");
    loadTexture(TextureType::ENEMY_MOSS_BAT_SEEK,   "Enemy/moss_bat/moss_bat_seek.png");
    loadTexture(TextureType::ENEMY_MOSS_BAT_ATTACK1,"Enemy/moss_bat/moss_bat_attack1.png");
    loadTexture(TextureType::ENEMY_MOSS_BAT_ATTACK2,"Enemy/moss_bat/moss_bat_attack2.png");
    loadTexture(TextureType::ENEMY_MOSS_BAT_HIT,    "Enemy/moss_bat/moss_bat_hit.png");
    loadTexture(TextureType::ENEMY_MOSS_BAT_DEAD,   "Enemy/moss_bat/moss_bat_death.png");
    loadTexture(TextureType::ENEMY_GIANT_BATS_IDLE,      "Enemy/giant_bat/giant_bat_idle.png");
    loadTexture(TextureType::ENEMY_GIANT_BATS_PATROL,    "Enemy/giant_bat/giant_bat_fly.png");
    loadTexture(TextureType::ENEMY_GIANT_BATS_SEEK,      "Enemy/giant_bat/giant_bat_fly.png");
    loadTexture(TextureType::ENEMY_GIANT_BATS_ATTACK1,   "Enemy/giant_bat/giant_bat_spawn.png");
    loadTexture(TextureType::ENEMY_GIANT_BATS_ATTACK2,   "Enemy/giant_bat/giant_bat_smash_start.png");
    loadTexture(TextureType::ENEMY_GIANT_BATS_SMASH_LOOP,"Enemy/giant_bat/giant_bat_smash_loop.png");
    loadTexture(TextureType::ENEMY_GIANT_BATS_SMASH_END, "Enemy/giant_bat/giant_bat_smash_end.png");
    loadTexture(TextureType::ENEMY_GIANT_BATS_HIT,       "Enemy/giant_bat/giant_bat_hit.png");
    loadTexture(TextureType::ENEMY_GIANT_BATS_DEAD,      "Enemy/giant_bat/giant_bat_death.png");
    loadTexture(TextureType::ENEMY_CAVE_RAT_IDLE,   "Enemy/cave_rat/cave_rat_idle.png");
    loadTexture(TextureType::ENEMY_CAVE_RAT_PATROL, "Enemy/cave_rat/cave_rat_run.png");
    loadTexture(TextureType::ENEMY_CAVE_RAT_SEEK,   "Enemy/cave_rat/cave_rat_run.png");
    loadTexture(TextureType::ENEMY_CAVE_RAT_ATTACK1,"Enemy/cave_rat/cave_rat_dash.png");
    loadTexture(TextureType::ENEMY_CAVE_RAT_ATTACK2,"Enemy/cave_rat/cave_rat_bite.png");
    loadTexture(TextureType::ENEMY_CAVE_RAT_HIT,    "Enemy/cave_rat/cave_rat_hit.png");
    loadTexture(TextureType::ENEMY_CAVE_RAT_DEAD,   "Enemy/cave_rat/cave_rat_death.png");
    loadTexture(TextureType::ENEMY_PREDATOR_CAT_IDLE,   "Enemy/predator_cat/predator_cat_idle.png");
    loadTexture(TextureType::ENEMY_PREDATOR_CAT_PATROL, "Enemy/predator_cat/predator_cat_walk.png");
    loadTexture(TextureType::ENEMY_PREDATOR_CAT_SEEK,   "Enemy/predator_cat/predator_cat_walk.png");
    loadTexture(TextureType::ENEMY_PREDATOR_CAT_ATTACK1,"Enemy/predator_cat/predator_cat_bite.png");
    loadTexture(TextureType::ENEMY_PREDATOR_CAT_HIT,    "Enemy/predator_cat/predator_cat_hit.png");
    loadTexture(TextureType::ENEMY_PREDATOR_CAT_DEAD,   "Enemy/predator_cat/predator_cat_death.png");
    loadTexture(TextureType::ENEMY_MOUNTAIN_CAT_IDLE,   "Enemy/mountain_cat/mountain_cat_idle.png");
    loadTexture(TextureType::ENEMY_MOUNTAIN_CAT_PATROL, "Enemy/mountain_cat/mountain_cat_walk.png");
    loadTexture(TextureType::ENEMY_MOUNTAIN_CAT_SEEK,   "Enemy/mountain_cat/mountain_cat_walk.png");
    loadTexture(TextureType::ENEMY_MOUNTAIN_CAT_ATTACK1,"Enemy/mountain_cat/mountain_cat_bite.png");
    loadTexture(TextureType::ENEMY_MOUNTAIN_CAT_HIT,    "Enemy/mountain_cat/mountain_cat_hit.png");
    loadTexture(TextureType::ENEMY_MOUNTAIN_CAT_DEAD,   "Enemy/mountain_cat/mountain_cat_death.png");

    loadTexture(TextureType::BOSS_GIANT_RAT_IDLE, "Boss/giant_rat/giant_rat_idle.png");
    loadTexture(TextureType::BOSS_GIANT_RAT_RUN,  "Boss/giant_rat/giant_rat_run.png");
    loadTexture(TextureType::BOSS_GIANT_RAT_BITE, "Boss/giant_rat/giant_rat_bite.png");
    loadTexture(TextureType::BOSS_GIANT_RAT_HURT, "Boss/giant_rat/giant_rat_hurt.png");
    loadTexture(TextureType::BOSS_GIANT_RAT_DEAD, "Boss/giant_rat/giant_rat_death.png");

    loadTexture(TextureType::BOSS_GUARDIAN_IDLE,   "Boss/guardian/guardian_idle.png");
    loadTexture(TextureType::BOSS_GUARDIAN_MOVE,   "Boss/guardian/guardian_move.png");
    loadTexture(TextureType::BOSS_GUARDIAN_ATTACK, "Boss/guardian/guardian_attack.png");
    loadTexture(TextureType::BOSS_GUARDIAN_DEAD,   "Boss/guardian/guardian_death.png");
    loadTexture(TextureType::BOSS_MERCHANT_IDLE,        "Boss/merchant/merchant_idle.png");
    loadTexture(TextureType::BOSS_MERCHANT_RUN,         "Boss/merchant/merchant_run.png");
    loadTexture(TextureType::BOSS_MERCHANT_ATTACK,      "Boss/merchant/merchant_attack.png");
    loadTexture(TextureType::BOSS_MERCHANT_DASH_ATTACK, "Boss/merchant/merchant_dash_attack.png");
    loadTexture(TextureType::BOSS_MERCHANT_DASH,        "Boss/merchant/merchant_dash.png");
    loadTexture(TextureType::BOSS_MERCHANT_SLIDE,       "Boss/merchant/merchant_slide.png");
    loadTexture(TextureType::BOSS_MERCHANT_CROUCH,      "Boss/merchant/merchant_crouch.png");
    loadTexture(TextureType::BOSS_MERCHANT_JUMP,        "Boss/merchant/merchant_jump.png");
    loadTexture(TextureType::BOSS_MERCHANT_FALL,        "Boss/merchant/merchant_fall.png");
    loadTexture(TextureType::BOSS_MERCHANT_HURT,        "Boss/merchant/merchant_hurt.png");
    loadTexture(TextureType::BOSS_MERCHANT_DEAD,        "Boss/merchant/merchant_death.png");
    loadTexture(TextureType::BOSS_BROTHER_IDLE, "Boss/brother/brother_idle.png");
    loadTexture(TextureType::BOSS_BROTHER_WALK, "Boss/brother/brother_walk.png");
    loadTexture(TextureType::BOSS_BROTHER_RUN, "Boss/brother/brother_run.png");
    loadTexture(TextureType::BOSS_BROTHER_ROAR, "Boss/brother/brother_roar.png");
    loadTexture(TextureType::BOSS_BROTHER_BITE, "Boss/brother/brother_bite.png");
    loadTexture(TextureType::BOSS_BROTHER_CROUCH, "Boss/brother/brother_crouch.png");
    loadTexture(TextureType::BOSS_BROTHER_JUMP, "Boss/brother/brother_jump.png");
    loadTexture(TextureType::BOSS_BROTHER_FALL, "Boss/brother/brother_fall.png");
    loadTexture(TextureType::BOSS_BROTHER_POUNCE, "Boss/brother/brother_pounce.png");
    loadTexture(TextureType::BOSS_BROTHER_LAND, "Boss/brother/brother_land.png");
    loadTexture(TextureType::BOSS_BROTHER_CURL, "Boss/brother/brother_curl.png");
    loadTexture(TextureType::BOSS_BROTHER_HURT, "Boss/brother/brother_hurt.png");
    loadTexture(TextureType::BOSS_BROTHER_DEAD, "Boss/brother/brother_death.png");


    loadSound(SoundType::SFX_FOOTSTEPS,"Sound/footstep/concrete_step.wav");
    loadSound(SoundType::SFX_JUMP, "Sound/Jump/Jump.wav");
    loadSound(SoundType::SFX_ATTACK_SLASH_HIT, "Sound/Slash/Hit/Hit.wav");
    loadSound(SoundType::SFX_ATTACK_SLASH_COLLISION,"Sound/Slash/Collision/Slash_Collision.wav");
    loadSound(SoundType::SFX_UI_MOVE,   "Sound/UI/ui_move.wav");
    loadSound(SoundType::SFX_UI_CONFIRM,"Sound/UI/ui_confirm.wav");
    loadSound(SoundType::SFX_UI_ENTER,  "Sound/UI/ui_enter.wav");
    loadSound(SoundType::SFX_UI_PLAY,   "Sound/UI/ui_play.wav");
    loadSound(SoundType::SFX_UI_OPEN,   "Sound/UI/ui_open.wav");
    loadSound(SoundType::SFX_UI_QUIT,   "Sound/UI/ui_quit.wav");
    loadSound(SoundType::SFX_UI_INTRO,  "Sound/UI/ui_intro.wav");

    // surfaces + environment one-shots (Sound/footstep, Sound/Ambient_Environment/oneshot)
    loadSound(SoundType::SFX_FOOTSTEP_GRASS,  "Sound/footstep/footsteps_grass_01.wav");
    loadSound(SoundType::SFX_FOOTSTEP_LEAVES, "Sound/footstep/footsteps_leaves_01.wav");
    loadSound(SoundType::SFX_FOOTSTEP_SNOW,   "Sound/footstep/footsteps_snow_01.wav");
    loadSound(SoundType::SFX_THUNDER,      "Sound/Ambient_Environment/oneshot/thunder_close_01.wav");
    loadSound(SoundType::SFX_WIND_GUST,    "Sound/Ambient_Environment/oneshot/wind_gust_01.wav");
    loadSound(SoundType::SFX_PARRY,        "Sound/Parry/Parry.wav");

    for(const auto & texture: m_textureTable){
        SDL_SetTextureScaleMode(texture,SDL_SCALEMODE_NEAREST);
    }
}