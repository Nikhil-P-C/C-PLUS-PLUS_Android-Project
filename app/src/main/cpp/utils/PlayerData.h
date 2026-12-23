//
// Created by LENOVO on 05-05-2026.
//
#pragma once

#include <string>
#include <array>
#include <algorithm>
#include "utils/Upgrades.h"

// Oreomon & Noobeta's side quest: find their lost friend Pisuke somewhere in the levels ahead.
enum class PisukeQuest{ NONE, DENIED, ACCEPTED, RESCUED, FAILED };
// The hidden alien branch (a secret warp, N record, leads in): 24 docking bay, 25 Commander (mini boss), 26 reactor deck,
// 27 the Enslaved Ancestor (final boss). Beating it brings you back to the level (and spot) you entered from.
constexpr int ALIEN_FIRST_LEVEL = 24;
constexpr int ALIEN_LAST_LEVEL  = 27;
inline bool isAlienLevel(int level){ return level >= ALIEN_FIRST_LEVEL && level <= ALIEN_LAST_LEVEL; }

// the levels whose .txt holds a J line (Pisuke's cage). Keep in sync with assets/Levels.
inline bool pisukeLevelExists(int level){ return level == 5 || level == 7 || level == 9; }

enum PlayerSkin{
    YELLOW=0,
    BLUE=1,
    RED=2,
    GREEN=3
};
class PlayerDetail{
private:
    PlayerDetail() = default;
public:
    PlayerSkin getPlayerSkin(){
        return m_playerSkin;
    }
    std::string& getPlayerName(){
        return m_name;
    }
    int getScore() const{
        return m_fruitCollectionScore;
    }
    int getPlayerHP() const{
        return m_hp;
    }
    float getMagic() const{
        return m_magic;
    }
    float getMaxMagic() const{
        return m_maxMagic;
    }
    unsigned int getLastHitTime() const{
        return m_lastHit;
    }
    bool isInvincible() const{
        return m_isInvincible;
    }
    // ---- fruit = the merchant's currency -------------------------------------------------------------------------------
    // (getScore() also counts kill score, so the wallet is separate: it goes UP when fruit is picked up and DOWN in the shop)
    int  getFruit() const{ return m_fruit; }
    void addFruit(int amount){ m_fruit += amount; }
    bool spendFruit(int amount){
        if(amount < 0 || m_fruit < amount) return false;
        m_fruit -= amount;
        return true;
    }

    // ---- merchant upgrades (tables in utils/Upgrades.h) -------------------------------------------------------------------
    int  getUpgradeLevel(Upgrades::Kind kind) const{ return m_upgrade[kind]; }
    bool isUpgradeMaxed(Upgrades::Kind kind) const{ return m_upgrade[kind] >= Upgrades::MAX_LEVEL[kind]; }
    // fruit price of the next level, -1 when the upgrade is already maxed
    int  nextUpgradeCost(Upgrades::Kind kind) const{
        return isUpgradeMaxed(kind) ? -1 : Upgrades::COST[kind][m_upgrade[kind]];
    }
    bool canBuyUpgrade(Upgrades::Kind kind) const{
        return !isUpgradeMaxed(kind) && m_fruit >= nextUpgradeCost(kind);
    }
    // pays and raises the level. A new heart also arrives full (+1 hp), like a fresh container. false if it cannot be bought.
    bool buyUpgrade(Upgrades::Kind kind){
        if(!canBuyUpgrade(kind)) return false;
        m_fruit -= nextUpgradeCost(kind);
        ++m_upgrade[kind];
        if(kind == Upgrades::HEART) ++m_hp;
        return true;
    }
    // the five levels as a plain array: that is all a save file has to store (fruit, hp and magic are the other three numbers)
    std::array<int, Upgrades::COUNT> getUpgradeLevels() const{
        std::array<int, Upgrades::COUNT> out{};
        for(int i = 0; i < Upgrades::COUNT; ++i) out[i] = m_upgrade[i];
        return out;
    }
    void setUpgradeLevels(const std::array<int, Upgrades::COUNT>& levels){
        for(int i = 0; i < Upgrades::COUNT; ++i) m_upgrade[i] = std::clamp(levels[i], 0, Upgrades::MAX_LEVEL[i]);
    }

    // The Merchant (hidden boss) has been beaten: every upgrade jumps to its top level for free, the new hearts arrive full, and the
    // shopkeeper never appears again. Kept until resetRun().
    bool isMerchantDefeated() const{ return m_merchantDefeated; }
    void unlockAllUpgrades(){
        const int heartsBefore = m_upgrade[Upgrades::HEART];
        for(int i = 0; i < Upgrades::COUNT; ++i) m_upgrade[i] = Upgrades::MAX_LEVEL[i];
        m_hp += m_upgrade[Upgrades::HEART] - heartsBefore;     // same as buying them: each new heart arrives full
        m_merchantDefeated = true;
    }

    // what the upgrades mean for the game
    int   getMaxHP() const{ return Upgrades::BASE_HEARTS + m_upgrade[Upgrades::HEART]; }
    float slashRangeMul() const{ return Upgrades::SLASH_RANGE_MUL[m_upgrade[Upgrades::SLASH_RANGE]]; }
    float slashDamageMul() const{ return Upgrades::SLASH_DAMAGE_MUL[m_upgrade[Upgrades::SLASH_DAMAGE]]; }
    float beamDamageMul() const{ return Upgrades::BEAM_DAMAGE_MUL[m_upgrade[Upgrades::BEAM]]; }
    float beamCostMul() const{ return Upgrades::BEAM_COST_MUL[m_upgrade[Upgrades::BEAM]]; }
    bool  dashPhasesHazards() const{ return m_upgrade[Upgrades::DASH] > 0; }

    // ---- Oreomon / Noobeta / Pisuke quest + the "last stand" buff it unlocks ------------------------------------------------
    PisukeQuest getPisukeQuest() const{ return m_pisukeQuest; }
    int  getPisukeLevel() const{ return m_pisukeLevel; }               // the level Pisuke is waiting in (-1 = none)
    void acceptPisukeQuest(int level){ m_pisukeQuest = PisukeQuest::ACCEPTED; m_pisukeLevel = level; }
    void denyPisukeQuest(){ if(m_pisukeQuest == PisukeQuest::NONE) m_pisukeQuest = PisukeQuest::DENIED; }
    // Pisuke was freed: the buff is his thank-you gift. It is usable at once and re-arms on every level from now on.
    void rescuePisuke(){ m_pisukeQuest = PisukeQuest::RESCUED; m_lastStandUnlocked = true; m_lastStandReady = true; }
    bool hasLastStand() const{ return m_lastStandUnlocked; }
    bool isLastStandReady() const{ return m_lastStandReady; }
    // a hit that would end you on your last heart: true once per level, you stay on that heart instead
    bool consumeLastStand(){ if(!m_lastStandReady) return false; m_lastStandReady = false; m_lastStandBroke = true; return true; }
    // the HUD polls this once: true right after the golden aura was spent (it plays the shatter)
    bool takeLastStandBroke(){ const bool b = m_lastStandBroke; m_lastStandBroke = false; return b; }
    // called by GameState when a level is built: re-arms the buff, and the quest fails if you walked past Pisuke's level
    void onLevelLoaded(int level){
        m_lastStandReady = m_lastStandUnlocked;
        if(m_pisukeQuest == PisukeQuest::ACCEPTED && !isAlienLevel(level) && level > m_pisukeLevel) m_pisukeQuest = PisukeQuest::FAILED;
    }

    // ---- the hidden alien branch: where you came in, so the way out puts you back there ---------------------------------------
    void beginAlienBranch(int fromLevel, float x, float y){ m_alienFrom = fromLevel; m_alienX = x; m_alienY = y; m_alienReturnPending = false; }
    // the branch is finished: the level to go back to (level 0 if you jumped in with the debug menu). The spawn spot is kept for takeAlienReturnSpawn.
    int endAlienBranch(){
        const int to = (m_alienFrom >= 0) ? m_alienFrom : 0;
        m_alienReturnPending = (m_alienFrom >= 0);
        m_alienReturnLevel = to;
        m_alienFrom = -1;
        return to;
    }
    // GameState asks when it builds a level: true once, for the level you return to
    bool takeAlienReturnSpawn(int level, float& x, float& y){
        if(!m_alienReturnPending || level != m_alienReturnLevel) return false;
        x = m_alienX; y = m_alienY; m_alienReturnPending = false;
        return true;
    }

    // a fresh run: new game / back to the title screen. Score, fruit, upgrades, hearts and magic all start over.
    void resetRun(){
        m_fruitCollectionScore = 0;
        m_fruit = 0;
        for(int& level : m_upgrade) level = 0;
        m_merchantDefeated = false;
        m_pisukeQuest = PisukeQuest::NONE;
        m_pisukeLevel = -1;
        m_lastStandUnlocked = false;
        m_lastStandReady = false;
        m_lastStandBroke = false;
        m_alienFrom = -1;
        m_alienReturnPending = false;
        m_hp = getMaxHP();
        m_magic = Upgrades::STARTING_MAGIC;
        m_isInvincible = false;
    }

    void setPlayerSkin(PlayerSkin skin){
        m_playerSkin = skin;
    }
    void setPlayerName(const std::string& newName){
        m_name = newName;
    }
    void addScore(int score){
        m_fruitCollectionScore += score;
    }
    void setScore(int score){
        m_fruitCollectionScore = score;
    }
    void setLastHitTime(unsigned int newTime){
        m_lastHit=newTime;
    }
    void addPlayerHP(int factorRaise){
        m_hp += factorRaise;
    }
    void subPlayerHP(int factorDeduct){
        m_hp -= factorDeduct;
    }
    void setPlayerHP(int value){
        m_hp = value;
    }
    // magic comes ONLY from landing slashes on enemies / bosses (GameState::awardHitMagic): no regeneration, no other source
    void addMagic(float amount){
        m_magic += amount;
        if(m_magic > m_maxMagic) m_magic = m_maxMagic;
    }
    void subMagic(float amount){
        m_magic -= amount;
        if(m_magic < 0.0f) m_magic = 0.0f;
    }
    void setMagic(float value){
        m_magic = value;
    }
    void setInvincibility(bool invincibility){
        m_isInvincible = invincibility;
    }
    static PlayerDetail& getInstance(){
        static PlayerDetail instance;
        return instance;
    }
private:
    int m_fruitCollectionScore = 0;
    int m_fruit = 0;                                   // spendable fruit (the merchant's currency)
    int m_upgrade[Upgrades::COUNT] = {0,0,0,0,0};      // levels bought, see utils/Upgrades.h
    PisukeQuest m_pisukeQuest = PisukeQuest::NONE;     // Oreomon & Noobeta's quest (reset every run)
    int  m_pisukeLevel = -1;
    bool m_lastStandUnlocked = false;                  // Pisuke's gift: survive a lethal hit once per level
    bool m_lastStandReady = false;
    bool m_lastStandBroke = false;
    int   m_alienFrom = -1;                           // level the hidden warp was entered from (-1 = not in the branch)
    float m_alienX = 0.0f, m_alienY = 0.0f;            // where the player stood in it (top-left of the player)
    bool  m_alienReturnPending = false;
    int   m_alienReturnLevel = -1;
    bool m_merchantDefeated = false;                   // the hidden Merchant boss was beaten (see unlockAllUpgrades)
    unsigned int m_lastHit =0;
    int m_hp = Upgrades::BASE_HEARTS;
    float m_magic = Upgrades::STARTING_MAGIC;
    float m_maxMagic = Upgrades::MAX_MAGIC;
    bool m_isInvincible=false;
    std::string m_name = "Name";
    PlayerSkin m_playerSkin = PlayerSkin::YELLOW; //default:0(yellow) , 1(blue),2(red),3(green)
};