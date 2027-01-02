//
// Created by LENOVO on 06-08-2026.
//
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include "LevelLoader.h"
#include "LevelTypeConverter.h"

void LevelLoader::parseLine(const std::string& line) {
    std::istringstream stream(line);

    char recordType;

    if (!(stream >> recordType)) {
        return; // empty or whitespace-only line, nothing to parse
    }


//    S spawn
//    W walls
//    P Platforms
//    G Grounds
//    B Blocks
//    F Fruits
//    T Traps
//    C CheckPoint
    switch(recordType){
        case 'S':
            parseSpawn(stream);
            break;
        case 'W':
            parseWalls(stream);
            break;
        case 'P':
            parsePlatforms(stream);
            break;
        case 'G':
            parseGrounds(stream);
            break;
        case 'B':
            parseBlocks(stream);
            break;
        case 'F':
            parseFruits(stream);
            break;
        case 'O':
            parseDecor(stream);
            break;
        case 'T':
            parseTraps(stream);
            break;
        case 'E':
            parseEnemy(stream);
            break;
        case 'I':
            parseInteractable(stream);
            break;
        case 'V':
            parseMerchant(stream);
            break;
        case 'U':
            parseAsuka(stream);
            break;
        case 'Q':
            parseQuestGiver(stream);
            break;
        case 'N':
            parseSecretDoor(stream);
            break;
        case 'J':
            parsePisuke(stream);
            break;
        case 'K':
            parseBoss(stream);
            break;
        case 'A':
            parseBossArena(stream);
            break;
        case '#':
            break;   // comment line
        case 'C':
            parseCheckPoint(stream);
            break;
        case 'R':
            parseWallCollisionRect(stream);
            break;
        case 'Y':
            parseLayer(stream, true);
            break;
        case 'X':
            parseLayer(stream, false);
            break;
        case 'D':
            parseAmbient(stream);
            break;
        case 'L':
            parseLight(stream);
            break;
        case 'Z':
            parseWeather(stream);
            break;
        case 'H':
            parseDarkRoom(stream);
            break;
        case 'M':
            parseMusic(stream);
            break;
        default:
            LOGI("Failed to decode:%c",recordType);
    }

}

void LevelLoader::parseSpawn(std::istringstream& ss) {

    float spawnX =0;float spawnY =0;

    ss>>spawnX>>spawnY;

    if (ss.fail()) {
        LOGE("Malformed trap line: failed parsing fixed fields");
        return;
    }

    m_player.x=spawnX;
    m_player.y=spawnY;
    m_hasSpawn = true;

}

void LevelLoader::parseWalls(std::istringstream& ss) {
    float x=0.00f,y=0.00f,w=0.00f,h=0.00f;
    std::string spriteType;
    std::string colliderType;

    ss>>x>>y>>w>>h>>spriteType>>colliderType;

    if (ss.fail()) {
        LOGE("Malformed wall line: failed parsing fixed fields");
        return;
    }

    SpriteType sprite = toSpriteType(spriteType);
    ColliderType collider = toColliderType(colliderType);
    if(sprite == SpriteType::COUNT){
        LOGI("invalid type for wall");
        return;
    }
    if(collider == ColliderType::NONE){
        LOGI("invalid type for wall");
        return;
    }
    m_levelWalls.emplace_back(x,y,w,h,sprite,collider);
}

void LevelLoader::parsePlatforms(std::istringstream& ss) {
    float x=0.00f,y=0.00f,w=0.00f,h=0.00f;
    std::string spriteType;
    std::string colliderType;

    ss>>x>>y>>w>>h>>colliderType>>spriteType;

    if (ss.fail()) {
        LOGE("Malformed platform line: failed parsing fixed fields");
        return;
    }

    SpriteType sprite = toSpriteType(spriteType);
    ColliderType collider = toColliderType(colliderType);
    if(sprite == SpriteType::COUNT){
        LOGI("invalid type for platform");
        return;
    }
    if(collider == ColliderType::NONE){
        LOGI("invalid type for platform");
        return;
    }
    m_platforms.emplace_back(x,y,w,h,collider,sprite);
}

void LevelLoader::parseGrounds(std::istringstream& ss) {
    float x=0.00f,y=0.00f,w=0.00f,h=0.00f;
    std::string typeStr;
    std::string colliderTypeStr;

    ss>>x>>y>>w>>h>>typeStr>>colliderTypeStr;

    if (ss.fail()) {
        LOGE("Malformed ground line: failed parsing fixed fields");
        return;
    }

    SpriteType sprite = toSpriteType(typeStr);
    ColliderType collider = toColliderType(colliderTypeStr);

    if(sprite == SpriteType::COUNT){
        LOGI("invalid type for ground");
        return;
    }
    if(collider == ColliderType::NONE){
        LOGI("invalid type for ground");
        return;
    }
    m_grounds.emplace_back(x,y,w,h,sprite,collider);
}

void LevelLoader::parseBlocks(std::istringstream& ss) {
    float x=0.00f,y=0.00f,w=0.00f,h=0.00f;
    std::string variantStr;
    std::string typeStr;

    ss>>x>>y>>w>>h>>variantStr>>typeStr;

    if (ss.fail()) {
        LOGE("Malformed blocks line: failed parsing fixed fields");
        return;
    }

    BlockVariant variant = toBlockVariant(variantStr);
    BlockType type = toBlockType(typeStr);
    if(variant == BlockVariant::NONE){
        LOGI("invalid type for block");
        return;
    }
    if(type == BlockType::NONE){
        LOGI("invalid type for block");
        return;
    }
    m_blocks.emplace_back(x,y,w,h,variant,type);
}

void LevelLoader::parseFruits(std::istringstream& ss) {
    float x=0.00f,y=0.00f;
    std::string typeStr;

    ss>>x>>y>>typeStr;

    if (ss.fail()) {
        LOGE("Malformed fruits line: failed parsing fixed fields");
        return;
    }

    FruitType type = toFruitType(typeStr);
    if(type == FruitType::NONE){
        LOGI("invalid type for fruit");
        return;
    }
    m_fruits.emplace_back(x,y,type);
}

// O x y variant [FLIP] [BREAKABLE|UNBREAKABLE]   |   O SET <level set>
// variant 1-8 = props (breakable by default), 9-12 = monuments (interactable, unbreakable by default)
// X SET <folder>  |  X SHADE y0 y1 cameraY
// X|Y x y w h parallaxX parallaxY animated file [repeat= anim= drift= bob= mirror over=terrain fade= travel= boss2= mood=]
void LevelLoader::parseLayer(std::istringstream& ss, bool foreground){
    std::string first;
    if(!(ss >> first)) return;
    if(first == "SET"){ ss >> m_artSet; return; }
    if(first == "SHADE"){ ss >> m_shade[0] >> m_shade[1] >> m_shade[2]; return; }
    BackGroundElement e;
    std::istringstream head(first);
    std::string animated;
    if(!(head >> e.rect.x) || !(ss >> e.rect.y >> e.rect.w >> e.rect.h >> e.parallaxFloatX >> e.parallaxFloatY >> animated >> e.file)
       || e.file.find('.') == std::string::npos){
        LOGE("Bad layer line (x y w h parallaxX parallaxY animated file)");
        return;
    }
    e.isAnimated = animated == "true";
    std::string option;
    while(ss >> option){
        const size_t eq = option.find('=');
        const std::string key = option.substr(0, eq);
        std::string value = eq == std::string::npos ? "" : option.substr(eq + 1);
        if(key == "mood"){ e.mood = value; continue; }
        if(key == "boss2"){ e.boss2File = value; continue; }
        if(key == "over"){ e.overTerrain = value == "terrain"; continue; }
        if(key == "mirror"){ e.mirrorUp = true; continue; }
        for(char& c : value) if(c == ',') c = ' ';
        std::istringstream v(value);
        if(key == "repeat") v >> e.repeat;
        else if(key == "crop") v >> e.cropW >> e.cropH >> e.cropX >> e.cropY;
        else if(key == "anim") v >> e.frames >> e.cols >> e.frameMs;
        else if(key == "drift") v >> e.drift;
        else if(key == "bob") v >> e.bob;
        else if(key == "fade") v >> e.fadeFromCamY >> e.fadeDistance;
        else if(key == "travel"){ v >> e.travelRows; v >> e.travelFromCamY >> e.travelDistance; }
        else LOGE("Unknown layer option: %s", option.c_str());
    }
    if(e.cols < 1) e.cols = 1;
    if(e.repeat < 0.0f) e.repeat = 0.0f;
    (foreground ? m_foreGroundElements : m_backGroundElements).push_back(e);
}

void LevelLoader::parseDecor(std::istringstream& ss) {
    std::string first;
    if(!(ss >> first)) return;
    Decor d;
    int variant = 0;
    std::istringstream xs(first);
    if(!(xs >> d.x) || !(ss >> d.y >> variant) || variant < 1 || variant > DECOR_VARIANTS){
        LOGE("Malformed decor line (O x y 1..12 [FLIP] [BREAKABLE|UNBREAKABLE])");
        return;
    }
    d.variant = variant - 1;
    std::string option;
    while(ss >> option){
        if(option == "FLIP") d.flip = true;
        else if(option == "BREAKABLE") d.breakOverride = 1;
        else if(option == "UNBREAKABLE") d.breakOverride = 0;
        else if(option == "SAY"){                    // the rest of the line: SPEAKER page one|page two
            ss >> d.speaker;
            std::string rest, piece;
            std::getline(ss, rest);
            std::istringstream pages(rest);
            while(std::getline(pages, piece, '|')){
                const size_t a = piece.find_first_not_of(" \t\r"), b = piece.find_last_not_of(" \t\r");
                if(a != std::string::npos) d.lines.push_back(piece.substr(a, b - a + 1));
            }
            break;
        }
        else LOGE("Unknown decor option: %s", option.c_str());
    }
    m_decor.push_back(d);
}

void LevelLoader::parseTraps(std::istringstream& ss) {
    float x = 0.f, y = 0.f, startPath = 0.f, endPath = 0.f, speed = 0.f;
    std::string typeStr, statusStr, axisStr, shapeStr, colliderStr;

    ss >> x >> y >> typeStr >> statusStr >> startPath >> endPath >> speed >> axisStr >> shapeStr >> colliderStr;
    if (ss.fail()) {
        LOGE("Malformed trap line: failed parsing fixed fields");
        return;
    }

    TrapType type = toTrapType(typeStr);
    if (type == TrapType::NONE) {
        LOGE("Skipping trap with unknown type: %s", typeStr.c_str());
        return;
    }

    Trap trap;
    trap.x = x;
    trap.y = y;
    trap.baseX = x;//these are used as coords for starting corner of rect path must initialze them as spawn
    trap.baseY = y;
    trap.previousX = x;
    trap.previousY = y;
    trap.type = type;
    if(type == TrapType::MOVING_PLATFORM_GREY || type == TrapType::MOVING_PLATFORM_BROWN){
        LOGI("parseTraps: type=%d x=%.2f y=%.2f prevX=%.2f prevY=%.2f", (int)type, trap.x, trap.y, trap.previousX, trap.previousY);
    }
    trap.status = toTrapStatus(statusStr);
    trap.startPath = startPath;
    trap.endPath = endPath;
    trap.movingSpeed = speed;
    trap.axis = toPathAxis(axisStr);
    trap.pathShape = toPathShape(shapeStr);
    trap.colliderType = toColliderType(colliderStr);

    switch(type){
        case TrapType::SAW:
            parseSawTail(ss,trap);
            break;
        case TrapType::SPIKE_BALL:
            parseSpikeBallTail(ss,trap);
            break;
        default:
            parseGenericTail(ss,trap);
    }
    if(ss.fail()){
        LOGE("Malformed trap line: failed parsing tailing fields");
        return;
    }
    m_traps.push_back(trap);
}

// I x y w h SPEAKER line one|line two|line three
//   trigger area in world px; SPEAKER is one word (underscores -> spaces); each '|' piece is one dialog page
void LevelLoader::parseInteractable(std::istringstream& ss) {
    float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
    std::string speaker;
    ss >> x >> y >> w >> h >> speaker;
    if(ss.fail()){
        LOGE("Malformed interactable (I) line: failed parsing fixed fields");
        return;
    }
    std::string rest;
    std::getline(ss, rest);
    std::vector<std::string> lines;
    size_t start = 0;
    while(start <= rest.size()){
        size_t bar = rest.find('|', start);
        std::string piece = rest.substr(start, bar == std::string::npos ? std::string::npos : bar - start);
        const size_t a = piece.find_first_not_of(" \t\r");
        const size_t b = piece.find_last_not_of(" \t\r");
        if(a != std::string::npos) lines.push_back(piece.substr(a, b - a + 1));
        if(bar == std::string::npos) break;
        start = bar + 1;
    }
    if(lines.empty()){
        LOGE("Interactable has no dialog text, skipped");
        return;
    }
    m_interactables.emplace_back(x, y, w, h, speaker, lines);
}

// V x y [w h]
//   the merchant (upgrade shop, paid in fruit). x y = top-left of the trigger area, w h default to 64 x 208: use the same
//   x / y you would give an I line and he stands on the floor there. Interact opens the shop screen.
void LevelLoader::parseMerchant(std::istringstream& ss) {
    float x = 0.f, y = 0.f, w = 64.f, h = 208.f;
    ss >> x >> y;
    if(ss.fail()){
        LOGE("Malformed merchant (V) line: needs x y");
        return;
    }
    ss >> w >> h;                         // optional
    if(ss.fail()){ w = 64.f; h = 208.f; }
    std::vector<std::string> noLines;
    m_interactables.emplace_back(x, y, w, h, std::string("MERCHANT"), noLines);
    m_interactables.back().isMerchant = true;
}

// U x y [w h]
//   Asuka's Thursday cameo. Same trigger-area convention as V / I lines (w h default 64 x 208, she stands on the floor there).
//   Thursday = Asuka and her dialogue, any other day = a small note. The dialogue itself is built in InteractableBuilder::init.
void LevelLoader::parseAsuka(std::istringstream& ss) {
    float x = 0.f, y = 0.f, w = 64.f, h = 208.f;
    ss >> x >> y;
    if(ss.fail()){
        LOGE("Malformed Asuka (U) line: needs x y");
        return;
    }
    ss >> w >> h;                         // optional
    if(ss.fail()){ w = 64.f; h = 208.f; }
    std::vector<std::string> noLines;
    m_interactables.emplace_back(x, y, w, h, std::string("THURSDAY_GIRL"), noLines);
    m_interactables.back().isAsuka = true;
}

// N x y w h
//   Hidden warp to the alien branch (levels 24..27). Draw it where an unusual-looking segment of wall / ground should be;
//   walking into it teleports the player. The branch returns him to this spot when its final boss is dead.
void LevelLoader::parseSecretDoor(std::istringstream& ss) {
    SecretDoor d;
    ss >> d.x >> d.y >> d.w >> d.h;
    if(ss.fail()){
        LOGE("Malformed secret door (N) line: needs x y w h");
        return;
    }
    m_secretDoors.push_back(d);
}

// Q x y [w h]
//   Oreomon & Noobeta, the side-quest givers (same trigger-area convention as V / U / I lines, default 64 x 208).
void LevelLoader::parseQuestGiver(std::istringstream& ss) {
    float x = 0.f, y = 0.f, w = 64.f, h = 208.f;
    ss >> x >> y;
    if(ss.fail()){
        LOGE("Malformed quest giver (Q) line: needs x y");
        return;
    }
    ss >> w >> h;                         // optional
    if(ss.fail()){ w = 64.f; h = 208.f; }
    std::vector<std::string> noLines;
    m_interactables.emplace_back(x, y, w, h, std::string("OREOMON"), noLines);
    m_interactables.back().isQuestGiver = true;
}

// J x y [radius]
//   Pisuke, caged. He only exists in the level the quest picked (see InteractableBuilder::init); `radius` = how far (px) an
//   enemy may stand from him and still keep him caged (default 600).
void LevelLoader::parsePisuke(std::istringstream& ss) {
    float x = 0.f, y = 0.f, radius = 600.f;
    ss >> x >> y;
    if(ss.fail()){
        LOGE("Malformed Pisuke (J) line: needs x y");
        return;
    }
    ss >> radius;                         // optional
    if(ss.fail() || radius <= 0.f) radius = 600.f;
    std::vector<std::string> noLines;
    m_interactables.emplace_back(x, y, 64.f, 208.f, std::string("PISUKE"), noLines);
    m_interactables.back().isPisuke = true;
    m_interactables.back().guardRadius = radius;
}

// E x y ENEMY_TYPE pathStartX pathEndX speed [AERIAL]
//   x y            spawn position (world px). Ground enemies fall onto the floor, aerial ones hover at y
//   pathStartX/End the horizontal patrol line (px); x should lie between them
//   speed          patrol/chase speed in px/s
//   AERIAL         optional: flies (no gravity) instead of walking
// The enemy's starting attack is just its shortest-reach one; updateAI picks per attack from there.
void LevelLoader::parseEnemy(std::istringstream& ss) {
    float x = 0.f, y = 0.f, startPath = 0.f, endPath = 0.f, speed = 0.f;
    std::string typeStr;
    ss >> x >> y >> typeStr >> startPath >> endPath >> speed;
    if(ss.fail()){
        LOGE("Malformed enemy (E) line: failed parsing fixed fields");
        return;
    }
    EnemyType type = toEnemyType(typeStr);
    if(type == EnemyType::NONE) return;

    combatType combat = combatType::GROUND;
    std::string mode;
    if(ss >> mode && mode == "AERIAL") combat = combatType::AERIAL;

    const EnemyAIConfig* cfg = getEnemyAIConfig(type);
    AttackType attack = cfg ? cfg->attacks[0] : AttackType::NONE;
    m_enemies.emplace_back(x, y, type, EnemyAction::PATROL, attack, startPath, endPath, speed,
                           PathAxis::HORIZONTAL, PathShape::LINE, 0.0f, combat);
}

void LevelLoader::parseSawTail(std::istringstream& ss,Trap& trap) {
    float radius;
    bool showChain;

    ss>>radius>>std::boolalpha>>showChain;

    if(ss.fail()){
        LOGE("Malformed trap line: failed parsing tailing fields");
        return;
    }
    trap.radius =radius;
    trap.showChain =showChain;
}

void LevelLoader::parseSpikeBallTail(std::istringstream& ss,Trap& trap) {
    float radius;
    bool showChain;

    ss>>radius>>std::boolalpha>>showChain;

    if(ss.fail()){
        LOGE("Malformed trap line: failed parsing tailing fields");
        return;
    }
    trap.radius =radius;
    trap.showChain =showChain;
}

// optional last token on the trap line: UP | RIGHT | DOWN | LEFT (default UP) - see TrapOrientation
void LevelLoader::parseGenericTail(std::istringstream& ss,Trap& trap) {
    std::string orientation;
    if(ss>>orientation){
        trap.orientation = toTrapOrientation(orientation);
        if(!trapSupportsOrientation(trap.type) && trap.orientation != TrapOrientation::UP){
            LOGI("trap type %d can't be rotated, orientation %s ignored",(int)trap.type,orientation.c_str());
            trap.orientation = TrapOrientation::UP;
        }
    } else {
        ss.clear();   // no token = normal end of line, not a parse failure (parseTraps checks ss.fail())
    }
}

void LevelLoader::parseCheckPoint(std::istringstream& ss) {
    float x=0.00f,y=0.00f,w=0.00f,h=0.00f;
    std::string checkPointFlagAniType;

    ss>>x>>y>>w>>h>>checkPointFlagAniType;

    if(ss.fail()){
        LOGE("Malformed checkpoint line: failed parsing fixed fields");
        return;
    }

    CheckPointAni flagType = toCheckPointAniType(checkPointFlagAniType);

    m_checkPoint={x,y,w,h,flagType};
}
void LevelLoader::parseWallCollisionRect(std::istringstream& ss){
    float x=0.00f,y=0.00f,w=0.00f,h=0.00f;
    ss>>x>>y>>w>>h;
    if(ss.fail()){
        LOGE("Malformed wallCollisionRect line: failed parsing fixed fields");
        return;
    }
    m_wallCollisionRect = {x,y,w,h};
}
void LevelLoader::parseAmbient(std::istringstream& ss) {
    float darkness = 0.0f;
    ss>>darkness;
    if(ss.fail()){
        LOGE("Malformed ambient (D) line");
        return;
    }
    m_ambient.darkness = darkness;
    float radius = 0.0f, softness = 0.0f;
    if(ss>>radius>>softness){            // optional player light size
        m_ambient.playerRadius = radius;
        m_ambient.playerSoftness = softness;
    }
}

// Z TOKEN [TOKEN ...]   ambience/weather, e.g. "Z SNOW WIND", "Z AUTO RAIN", "Z STORM", "Z NONE"
void LevelLoader::parseWeather(std::istringstream& ss) {
    std::string tok;
    while(ss >> tok){
        for(auto& c : tok) c = (char)std::toupper((unsigned char)c);
        m_weatherTokens.push_back(tok);
    }
}

// H x y w h [fadeSeconds] [KEEP] [FORCE] [OPACITY=n] [SOFT=px]
//   a room that stays black until the player walks into it (see RoomDarkness.h)
void LevelLoader::parseDarkRoom(std::istringstream& ss) {
    DarkRoom r;
    ss>>r.x>>r.y>>r.w>>r.h;
    if(ss.fail() || r.w <= 0.0f || r.h <= 0.0f){
        LOGE("Malformed room (H) line: needs x y w h");
        return;
    }
    std::string tok;
    while(ss>>tok){
        for(auto& c : tok) c = (char)std::toupper((unsigned char)c);
        if(tok == "KEEP")       { r.keep = true; continue; }
        if(tok == "FORCE")      { r.force = true; continue; }
        if(tok.rfind("OPACITY=", 0) == 0){
            char* end = nullptr;
            const float o = std::strtof(tok.c_str() + 8, &end);
            if(end != tok.c_str() + 8) r.opacity = std::clamp(o, 0.0f, 1.0f);
            continue;
        }
        if(tok.rfind("SOFT=", 0) == 0){
            char* end = nullptr;
            const float sft = std::strtof(tok.c_str() + 5, &end);
            if(end != tok.c_str() + 5) r.soft = std::clamp(sft, 0.0f, 400.0f);
            continue;
        }
        char* end = nullptr;
        const float f = std::strtof(tok.c_str(), &end);
        if(end != tok.c_str() && *end == '\0') r.fade = std::clamp(f, 0.05f, 10.0f);
    }
    m_darkRooms.push_back(r);
}

void LevelLoader::parseLight(std::istringstream& ss) {
    LightSource l;
    int r=255,g=200,b=120;
    ss>>l.x>>l.y>>l.radius>>r>>g>>b>>l.intensity;
    if(ss.fail()){
        LOGE("Malformed light (L) line: failed parsing fixed fields");
        return;
    }
    l.r = (uint8_t)std::clamp(r,0,255);
    l.g = (uint8_t)std::clamp(g,0,255);
    l.b = (uint8_t)std::clamp(b,0,255);
    float flicker = 0.0f;
    int visible = 1;
    if(ss>>flicker){
        l.flicker = flicker;
        if(ss>>visible) l.visible = visible != 0;
    }
    m_lights.push_back(l);
}

// M file [gain]
//   background music of this level (looped). file is relative to the assets folder; a bare name like
//   cave.ogg means Sound/Music/cave.ogg. gain 0..1 trims this track (default 1). `M NONE` = silent level.
void LevelLoader::parseMusic(std::istringstream& ss) {
    std::string file;
    ss>>file;
    if(ss.fail()){
        LOGE("Malformed music (M) line");
        return;
    }
    float gain = 1.0f;
    if(ss>>gain) gain = std::clamp(gain,0.0f,2.0f);
    if(file == "NONE"){
        m_musicPath.clear();
        m_musicGain = 1.0f;
        m_musicExplicit = true;
        return;
    }
    if(file.find('/') == std::string::npos) file = "Sound/Music/" + file;
    m_musicPath = file;
    m_musicGain = gain;
    m_musicExplicit = true;
}

void LevelLoader::loadLevel(int level) {
    m_musicPath.clear();
    m_musicGain = 1.0f;
    m_musicExplicit = false;
    m_lights.clear();
    m_darkRooms.clear();
    m_decor.clear();
    m_backGroundElements.clear();
    m_foreGroundElements.clear();
    m_artSet.clear();
    m_shade[0] = m_shade[1] = m_shade[2] = 0.0f;
    m_enemies.clear();
    m_interactables.clear();
    m_secretDoors.clear();
    m_bosses.clear();
    m_hasBossArena = false;
    m_ambient = LevelAmbient{};
    m_weatherTokens.clear();
    m_hasSpawn = false;
    std::string content = loadFromFile("Levels/level_"+std::to_string(level)+".txt");

    std::istringstream stream(content);

    std::string line;
    while(std::getline(stream,line)){
        parseLine(line);
    }
    // no M record: use the convention Sound/Music/level_<n>.ogg (silent if that file doesn't exist)
    if(!m_musicExplicit) m_musicPath = "Sound/Music/level_" + std::to_string(level) + ".ogg";

    // the level's 'A' arena (if any) belongs to every boss in the level
    if(m_hasBossArena)
        for(Boss& b : m_bosses){ b.hasArena = true; b.arena = m_bossArena; }
}

// K x y BOSS_TYPE [phase1Music [phase2Music [phase3Music] [gain]]]  (phase 3 only exists for the Preacher)
//   a boss. x y = top-left of its hitbox (it falls onto the floor). The fight starts when the player walks
//   into the level's arena (see 'A'); the arena then locks (camera fixed, player can't leave) until the boss dies.
//   Music for the fight: phase 1 / phase 2 track. A bare file name means Sound/Music/Boss/<name>; '-' = use
//   the default Sound/Music/Boss/<biome>_<mini|main>_phase<1|2>.ogg. gain trims both tracks (default: per boss).
//   The level's own M record (or level_<n>.ogg) is the music BEFORE the fight and after the boss dies.
//   example:  K 3400 400 MOSS_BROODMOTHER
//   example:  K 3400 400 PEAK_REX_EMPEROR rex_p1.ogg rex_p2.ogg 0.9
void LevelLoader::parseBoss(std::istringstream& ss) {
    float x = 0.0f, y = 0.0f;
    std::string typeStr;
    ss >> x >> y >> typeStr;
    if(ss.fail()){ LOGE("Malformed boss (K) line"); return; }
    const BossType type = bossTypeFromName(typeStr);
    if(type == BossType::NONE){ LOGE("Unknown boss type: %s", typeStr.c_str()); return; }

    Boss boss(x, y, type);
    auto readTrack = [&](std::string& out){
        std::string f;
        if(!(ss >> f)) return false;
        if(f == "-") return true;                                        // keep the default
        if(f.find('/') == std::string::npos) f = "Sound/Music/Boss/" + f;
        out = f;
        return true;
    };
    if(readTrack(boss.musicPhase1) && readTrack(boss.musicPhase2)){
        std::string tok;
        if(ss >> tok){
            char* end = nullptr;
            const float g = std::strtof(tok.c_str(), &end);
            if(end && *end == '\0'){ boss.musicGain = std::clamp(g, 0.0f, 2.0f); }      // K ... p1 p2 gain
            else {                                                                         // K ... p1 p2 p3 [gain]
                if(tok != "-"){ if(tok.find('/') == std::string::npos) tok = "Sound/Music/Boss/" + tok; boss.musicPhase3 = tok; }
                float gain = 1.0f;
                if(ss >> gain) boss.musicGain = std::clamp(gain, 0.0f, 2.0f);
            }
        }
    }
    m_bosses.push_back(boss);
}

// A x y w h
//   the boss arena: the world rectangle the player is locked into during the fight. While it is locked the camera
//   stops following the player and sits centred on this rectangle, so it must fit on one screen
//   (<= 1600 x 720; wider than that is trimmed). Put it at the end of the level so the camera's normal clamp and
//   the lock agree, e.g. a 4000 px wide level -> A 2400 0 1600 704.
//   Without an 'A' record the arena is one screen wide, centred on the boss.
void LevelLoader::parseBossArena(std::istringstream& ss) {
    float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
    ss >> x >> y >> w >> h;
    if(ss.fail() || w <= 0.0f || h <= 0.0f){ LOGE("Malformed arena (A) line"); return; }
    m_bossArena = {x, y, w, h};
    m_hasBossArena = true;
}

LevelLoader::LevelLoader() {
}

std::string LevelLoader::loadFromFile(const std::string& filepath){

    SDL_IOStream* stream = SDL_IOFromFile(filepath.c_str(),"r");
    if(!stream){
        LOGE("Failure to load level files");
        return {};
    }
    Sint64 size = SDL_GetIOSize(stream);
    if(size < 0){
        LOGE("Invalid file size from the IO stream");
        return {};
    }
    std::string buffer(size,'\0');
    size_t read = SDL_ReadIO(stream,buffer.data(),size);
    SDL_CloseIO(stream);
    if (read != static_cast<size_t>(size)) {
        LOGE("Short read on level file: %s (got %zu of %lld)", filepath.c_str(), read, size);
    }
    return buffer;
}

LevelLoader::~LevelLoader() {

}
