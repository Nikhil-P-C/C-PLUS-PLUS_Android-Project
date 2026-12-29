#include "Interactables.h"
#include <algorithm>
#include <cmath>
#include <ctime>
#include <fstream>
#include "utils/utils.h"
#include "utils/PlayerData.h"
#include "States/GameState/GameState.h"   // SCALE, Camera

namespace {
    using MenuKit::Rgb;
    using MenuKit::Align;
    using MenuKit::mix;
    using MenuKit::smooth;
    using MenuKit::approach;
    using MenuKit::to8;

    // speech bubble layout (logical px, the game runs in a fixed 1600x720 space). It hangs from the TOP of the screen.
    constexpr float BUB_W = 1040.0f;
    constexpr float BUB_TOP = 34.0f;
    constexpr float BUB_PAD_X = 64.0f;
    constexpr float NAME_ROW_H = 66.0f;           // speaker header
    constexpr float BUB_PAD_BOTTOM = 50.0f;       // room for the "next" diamond / pager
    constexpr int   NAME_SIZE = 34;
    constexpr int   BODY_SIZE = 30;
    constexpr float CHARS_PER_SEC = 45.0f;        // typewriter speed (bytes/sec)
    constexpr size_t MAX_FX = 420;                // per pool (world / bubble)
    const Rgb WHITE{1.0f, 1.0f, 1.0f};

    bool overlaps(const SDL_FRect& a, const SDL_FRect& b){
        return a.x < b.x + b.w && a.x + a.w > b.x && a.y < b.y + b.h && a.y + a.h > b.y;
    }
    // is this byte the middle of a UTF-8 character?
    bool isContinuationByte(unsigned char c){ return (c & 0xC0) == 0x80; }

    // tiny xorshift: only used for visual randomness
    float frand(float a, float b){
        static uint32_t s = 0x9E3779B9u;
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return a + (b - a) * ((float)(s >> 8) * (1.0f / 16777216.0f));
    }
}

// ---- the merchant's body: flat shapes, no texture needed -----------------------------------------------------------------
namespace {
    SDL_FColor fcol(int r, int g, int b, float a = 1.0f){ return SDL_FColor{r / 255.0f, g / 255.0f, b / 255.0f, a}; }

    // convex polygon as a triangle fan
    void fillPoly(SDL_Renderer* renderer, const SDL_FPoint* pts, int n, SDL_FColor c){
        SDL_Vertex v[16];
        int idx[42];
        if(n < 3 || n > 16) return;
        for(int i = 0; i < n; ++i) v[i] = {pts[i], c, {0.0f, 0.0f}};
        for(int i = 0; i < n - 2; ++i){ idx[i*3] = 0; idx[i*3+1] = i + 1; idx[i*3+2] = i + 2; }
        SDL_RenderGeometry(renderer, nullptr, v, n, idx, (n - 2) * 3);
    }
    void fillCircle(SDL_Renderer* renderer, float cx, float cy, float r, SDL_FColor c){
        constexpr int N = 20;
        SDL_FPoint p[N];
        for(int i = 0; i < N; ++i){
            const float a = (float)i * (6.2831853f / (float)N);
            p[i] = {cx + std::cos(a) * r, cy + std::sin(a) * r};
        }
        SDL_Vertex v[N + 1];
        int idx[N * 3];
        v[0] = {{cx, cy}, c, {0.0f, 0.0f}};
        for(int i = 0; i < N; ++i){ v[i + 1] = {p[i], c, {0.0f, 0.0f}}; idx[i*3] = 0; idx[i*3+1] = i + 1; idx[i*3+2] = (i + 1) % N + 1; }
        SDL_RenderGeometry(renderer, nullptr, v, N + 1, idx, N * 3);
    }
    void fillRect(SDL_Renderer* renderer, float x, float y, float w, float h, SDL_FColor c){
        SDL_SetRenderDrawColorFloat(renderer, c.r, c.g, c.b, c.a);
        const SDL_FRect r{x, y, w, h};
        SDL_RenderFillRect(renderer, &r);
    }
}

void InteractableBuilder::drawMerchant(SDL_Renderer* renderer, const Interactable& it, const SDL_FRect& body, bool near) const{
    (void)it;
    if(!m_painter) return;
    const MenuTheme& th = MenuTheme::get();
    const float cx = body.x + body.w * 0.5f;
    const float feet = body.y + body.h - 64.0f;                 // the floor (I-line boxes reach 64 px into it)
    const float breathe = std::sin(m_time * 2.1f) * 2.0f;
    const float top = feet - 128.0f + breathe;                  // top of the hood

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    // the Merchant's idle sheet from the boss assets (6 frames of 69x44, 110 ms each, drawn x4 like the boss fight does).
    // The procedural body below is only the fallback if the sheet is missing.
    if(SDL_Texture* tex = Engine::Get().getAssetManager().getTexture(TextureType::BOSS_MERCHANT_IDLE)){
        constexpr int FRAMES = 6, FW = 69, FH = 44;
        constexpr float SCALE_ART = 4.0f, BODY_CX = 27.0f, FOOT_PAD = 1.0f;
        const int frame = (int)(m_time * 1000.0f / 110.0f) % FRAMES;
        const float dw = (float)FW * SCALE_ART, dh = (float)FH * SCALE_ART;
        const SDL_FRect dst{cx - BODY_CX * SCALE_ART, feet - (dh - FOOT_PAD * SCALE_ART), dw, dh};
        const SDL_FRect src{(float)(FW * frame), 0.0f, (float)FW, (float)FH};
        m_painter->shade(cx, feet + 2.0f, 130.0f, 22.0f, 0.55f);
        SDL_RenderTexture(renderer, tex, &src, &dst);
        if(near) m_painter->glow(cx, feet - 60.0f, 220.0f, 200.0f, th.accent(), 0.14f);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        return;
    }

    // soft shadow under him
    m_painter->shade(cx, feet + 2.0f, 130.0f, 22.0f, 0.55f);

    // the big pack on his back: roll on top, two straps
    fillRect(renderer, cx - 58.0f, feet - 104.0f + breathe, 40.0f, 74.0f, fcol(96, 68, 46));
    fillRect(renderer, cx - 58.0f, feet - 104.0f + breathe, 40.0f, 8.0f,  fcol(128, 94, 62));
    fillCircle(renderer, cx - 38.0f, feet - 112.0f + breathe, 17.0f, fcol(70, 90, 110));
    fillRect(renderer, cx - 52.0f, feet - 96.0f + breathe, 5.0f, 60.0f, fcol(60, 42, 30));

    // cloak: wide at the hem, narrow at the shoulders, with a lighter hem line
    const SDL_FPoint cloak[4] = {{cx - 26.0f, top + 44.0f}, {cx + 26.0f, top + 44.0f}, {cx + 46.0f, feet}, {cx - 46.0f, feet}};
    fillPoly(renderer, cloak, 4, fcol(40, 36, 70));
    const SDL_FPoint cloakFront[4] = {{cx - 8.0f, top + 50.0f}, {cx + 26.0f, top + 44.0f}, {cx + 46.0f, feet}, {cx + 6.0f, feet}};
    fillPoly(renderer, cloakFront, 4, fcol(52, 47, 90));
    fillRect(renderer, cx - 46.0f, feet - 6.0f, 92.0f, 6.0f, fcol(122, 104, 160));
    // boots
    fillRect(renderer, cx - 24.0f, feet - 4.0f, 18.0f, 6.0f, fcol(28, 24, 36));
    fillRect(renderer, cx + 8.0f,  feet - 4.0f, 18.0f, 6.0f, fcol(28, 24, 36));

    // hood + the dark opening with two warm eyes, looking right (toward the player coming in)
    fillCircle(renderer, cx + 2.0f, top + 30.0f, 29.0f, fcol(52, 47, 90));
    const SDL_FPoint hoodTip[3] = {{cx - 24.0f, top + 22.0f}, {cx - 6.0f, top - 4.0f}, {cx + 20.0f, top + 14.0f}};
    fillPoly(renderer, hoodTip, 3, fcol(52, 47, 90));
    fillCircle(renderer, cx + 10.0f, top + 33.0f, 18.0f, fcol(10, 8, 18));
    const float blink = (std::fmod(m_time, 3.7f) > 3.55f) ? 0.15f : 1.0f;
    m_painter->glow(cx + 7.0f,  top + 32.0f, 16.0f, 16.0f * blink, MenuKit::Rgb{1.0f, 0.82f, 0.45f}, 0.95f);
    m_painter->glow(cx + 20.0f, top + 32.0f, 16.0f, 16.0f * blink, MenuKit::Rgb{1.0f, 0.82f, 0.45f}, 0.95f);

    // lantern on a stick: swings a little, flickers, lights the ground and the cloak
    const float sway = std::sin(m_time * 1.7f) * 3.0f;
    const float lx = cx + 56.0f + sway, ly = top + 62.0f;
    SDL_SetRenderDrawColor(renderer, 70, 52, 38, 255);
    SDL_RenderLine(renderer, cx + 26.0f, top + 56.0f, lx, ly - 10.0f);
    fillRect(renderer, lx - 7.0f, ly - 10.0f, 14.0f, 4.0f, fcol(58, 46, 40));
    fillRect(renderer, lx - 7.0f, ly - 6.0f, 14.0f, 20.0f, fcol(255, 196, 96));
    fillRect(renderer, lx - 7.0f, ly + 14.0f, 14.0f, 3.0f, fcol(58, 46, 40));
    const float flick = 0.80f + 0.20f * std::sin(m_time * 13.0f) * std::sin(m_time * 7.3f + 1.0f);
    m_painter->glow(lx, ly + 4.0f, 150.0f, 150.0f, MenuKit::Rgb{1.0f, 0.72f, 0.32f}, (near ? 0.85f : 0.55f) * flick);
    m_painter->glow(lx, ly + 4.0f, 26.0f, 26.0f, MenuKit::Rgb{1.0f, 0.95f, 0.75f}, 0.95f);
    m_painter->glow(lx, feet, 230.0f, 46.0f, MenuKit::Rgb{1.0f, 0.70f, 0.30f}, 0.38f * flick);

    // a coin-sized fruit hovering over his hand = "shop" (so he reads differently from a talking NPC)
    if(near){
        const float bob = std::sin(m_time * 3.2f) * 4.0f;
        m_painter->glow(cx + 2.0f, top - 22.0f + bob, 54.0f, 54.0f, th.accent(), 0.40f);
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
}


// ---- Asuka: the Thursday-only cameo -------------------------------------------------------------------------------------
// On a Thursday (device local date) the U spot holds Asuka; on any other day it holds a small note she left behind.
// The number of DIFFERENT Thursdays you have met her is saved (asuka.sav in the app's pref folder), and her dialogue grows with it.
namespace {
    // set to 0..6 (0 = Sunday, 4 = Thursday) to test without waiting for the real day; -1 = use the device clock
    constexpr int ASUKA_DEBUG_WEEKDAY = -1;

    struct DayInfo{ int weekday = 0; int dayKey = 0; };
    DayInfo today(){
        std::time_t t = std::time(nullptr);
        std::tm lt{};
#ifdef _WIN32
        localtime_s(&lt, &t);
#else
        localtime_r(&t, &lt);
#endif
        DayInfo d;
        d.weekday = (ASUKA_DEBUG_WEEKDAY >= 0) ? ASUKA_DEBUG_WEEKDAY : lt.tm_wday;
        d.dayKey = lt.tm_year * 400 + lt.tm_yday;      // unique per calendar day
        return d;
    }

    struct AsukaSave{ int count = 0; int lastDay = -1; };   // count = different Thursdays met, lastDay = dayKey of the latest one
    std::string asukaSavePath(){
        char* base = SDL_GetPrefPath("OzoraStudio", "Game");
        if(!base) return std::string();
        std::string p = std::string(base) + "asuka.sav";
        SDL_free(base);
        return p;
    }
    AsukaSave loadAsuka(){
        AsukaSave sv;
        const std::string path = asukaSavePath();
        if(path.empty()) return sv;
        std::ifstream in(path);
        if(in) in >> sv.count >> sv.lastDay;
        if(!in || sv.count < 0){ sv = AsukaSave(); }
        return sv;
    }
    void storeAsuka(const AsukaSave& sv){
        const std::string path = asukaSavePath();
        if(path.empty()) return;
        std::ofstream out(path, std::ios::trunc);
        if(out) out << sv.count << ' ' << sv.lastDay << '\n';
    }
    // she is talked to: this Thursday counts once, however many times you press interact
    void commitAsukaVisit(){
        const DayInfo d = today();
        AsukaSave sv = loadAsuka();
        if(sv.lastDay == d.dayKey) return;
        ++sv.count;
        sv.lastDay = d.dayKey;
        storeAsuka(sv);
    }

    // Thursday dialogue, by which Thursday this is (1 = first ever)
    std::vector<std::string> asukaLines(int visit, bool metToday){
        if(metToday){   // she was already talked to today (re-entering the level, pressing interact again)
            return {
                    "FELIZ JUEVES",
                    "Still here? Hmph. I haven't gone anywhere, so don't look so relieved.",
                    "We already talked. Don't you have monsters to be bad at fighting?",
                    "Come back next week if you're so desperate for my company. ...Not that I'll be waiting."
            };
        }
        if(visit <= 1){
            return {
                    "FELIZ JUEVES",
                    "What? You've never seen someone like me before?",
                    "Don't look so lost. This cave was boring, so I went for a walk. That's all.",
                    "You're the one swinging that blade around down here, right? ...Hmph. I've seen worse.",
                    "Go on, then. Try to keep up. I might be around. Maybe."
            };
        }
        if(visit == 2){
            return {
                    "FELIZ JUEVES",
                    "You're back? Don't tell me you've been waiting all week!",
                    "...Don't answer that. Your face already did.",
                    "I was just passing through. Obviously. A genius like me has a very full schedule.",
                    "Try not to die before next Thursday. It would be embarrassing for both of us."
            };
        }
        if(visit == 3){
            return {
                    "FELIZ JUEVES",
                    "Again?! Three Thursdays now... no, I'm NOT keeping count. I'm just good at remembering things.",
                    "Did you get stronger at least? ...Hmm. Slightly less hopeless, I suppose.",
                    "Here's free advice, so don't read into it: dodge first, THEN slash. Even you can manage that.",
                    "Now go. You're blocking my light."
            };
        }
        // several Thursdays
        static const char* const extra[] = {
                "...Fine, stay. I'm only here because the lighting's good. Obviously.",
                "At this point I should charge rent for this spot.",
                "A normal person would have a hobby by now. Oh wait, yours is hitting things.",
                "Don't just stand there grinning, idiot. Go be useful.",
                "If you tell anyone I'm here every week, I'll deny everything."
        };
        const char* pick = extra[(visit - 4) % 5];
        return {
                "FELIZ JUEVES",
                "You really have nothing better to do on Thursdays?",
                pick,
                "Same time next week. ...I mean, IF I happen to be here. Which I won't be. Probably."
        };
    }

    // what is left on the floor on every other day (index = weekday, 0 = Sunday)
    std::vector<std::string> noteLines(int weekday, int met){
        static const char* const body[7] = {
                "Not here. Sundays are for people with nothing to prove. I'm busy being better than everyone. THURSDAY. - Thursday Girl.",
                "Monday?! Why would I be here on a Monday? Come back on Thursday, idiot. - Thursday Girl.",
                "Tuesday is not Thursday. Count again. - Thursday Girl.",
                "Wednesday. One more day. Don't look so desperate. - Thursday Girl.",
                "",
                "Friday. You missed me. Tough luck. Thursdays only. - Thursday Girl.",
                "Saturday? Do I look like I work weekends? Thursday. - Thursday Girl."
        };
        std::vector<std::string> v;
        v.push_back(body[weekday % 7][0] ? body[weekday % 7] : "Thursday.");
        if(met > 0) v.push_back("P.S. Yes, I noticed you keep showing up. No, it doesn't mean anything.");
        return v;
    }
}


void InteractableBuilder::drawAsuka(SDL_Renderer* renderer, const Interactable& it, const SDL_FRect& body, bool near) const{
    (void)it;
    if(!m_painter) return;
    const float cx = body.x + body.w * 0.5f;
    const float feet = body.y + body.h - 64.0f;
    const float breathe = std::sin(m_time * 1.9f) * 1.5f;
    const float top = feet - 120.0f + breathe;
    const float hairSway = std::sin(m_time * 1.3f) * 4.0f;
    const SDL_FColor hair = fcol(196, 82, 34), hairDark = fcol(150, 56, 26), skin = fcol(246, 214, 190);

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    m_painter->shade(cx, feet + 2.0f, 110.0f, 20.0f, 0.55f);

    // long hair behind the shoulders
    const SDL_FPoint back[4] = {{cx - 24.0f, top + 14.0f}, {cx + 22.0f, top + 14.0f}, {cx + 30.0f + hairSway, top + 88.0f}, {cx - 36.0f + hairSway, top + 94.0f}};
    fillPoly(renderer, back, 4, hairDark);

    // legs + boots (the right foot taps: she is not impressed by waiting)
    const float tap = std::max(0.0f, std::sin(m_time * 6.0f)) * 4.0f;
    fillRect(renderer, cx - 14.0f, feet - 44.0f, 10.0f, 42.0f, fcol(52, 36, 66));
    fillRect(renderer, cx + 5.0f,  feet - 44.0f - tap, 10.0f, 42.0f, fcol(52, 36, 66));
    fillRect(renderer, cx - 17.0f, feet - 4.0f, 17.0f, 6.0f, fcol(34, 24, 44));
    fillRect(renderer, cx + 4.0f,  feet - 4.0f - tap, 17.0f, 6.0f, fcol(34, 24, 44));

    // short skirt + red top with a lighter stripe
    fillRect(renderer, cx - 23.0f, feet - 54.0f, 46.0f, 14.0f, fcol(140, 28, 42));
    const SDL_FPoint torso[4] = {{cx - 17.0f, top + 44.0f}, {cx + 17.0f, top + 44.0f}, {cx + 22.0f, feet - 52.0f}, {cx - 22.0f, feet - 52.0f}};
    fillPoly(renderer, torso, 4, fcol(214, 52, 60));
    fillRect(renderer, cx - 3.0f, top + 46.0f, 6.0f, feet - top - 98.0f, fcol(250, 118, 96));

    // arms crossed
    fillRect(renderer, cx - 22.0f, top + 56.0f, 44.0f, 11.0f, skin);
    fillRect(renderer, cx - 22.0f, top + 56.0f, 44.0f, 3.0f, fcol(214, 52, 60));
    fillCircle(renderer, cx + 22.0f, top + 61.0f, 5.0f, skin);

    // head, fringe, scowl
    fillCircle(renderer, cx, top + 28.0f, 21.0f, skin);
    const SDL_FPoint fringe[7] = {{cx - 23.0f, top + 22.0f}, {cx - 14.0f, top + 4.0f}, {cx + 14.0f, top + 2.0f}, {cx + 23.0f, top + 22.0f},
                                  {cx + 10.0f, top + 24.0f}, {cx - 2.0f, top + 34.0f}, {cx - 12.0f, top + 24.0f}};
    fillPoly(renderer, fringe, 7, hair);
    const float blink = (std::fmod(m_time, 4.3f) > 4.15f) ? 0.2f : 1.0f;
    fillCircle(renderer, cx + 4.0f,  top + 31.0f, 4.0f * blink + 0.5f, fcol(70, 150, 225));
    fillCircle(renderer, cx + 15.0f, top + 31.0f, 4.0f * blink + 0.5f, fcol(70, 150, 225));
    SDL_SetRenderDrawColor(renderer, 110, 50, 30, 255);   // angry brows
    SDL_RenderLine(renderer, cx + 0.0f,  top + 25.0f, cx + 8.0f,  top + 28.0f);
    SDL_RenderLine(renderer, cx + 11.0f, top + 28.0f, cx + 19.0f, top + 25.0f);
    SDL_RenderLine(renderer, cx + 6.0f,  top + 40.0f, cx + 14.0f, top + 39.0f);   // pout

    // the two glowing hair clips
    const float clip = 0.75f + 0.25f * std::sin(m_time * 3.0f);
    for(const float dx : {-13.0f, 14.0f}){
        m_painter->glow(cx + dx, top + 10.0f, 30.0f, 30.0f, MenuKit::Rgb{1.0f, 0.55f, 0.20f}, 0.85f * clip);
        m_painter->glow(cx + dx, top + 10.0f, 9.0f, 9.0f, MenuKit::Rgb{1.0f, 0.92f, 0.70f}, 1.0f);
    }
    if(near) m_painter->glow(cx, top + 40.0f, 170.0f, 190.0f, MenuKit::Rgb{1.0f, 0.45f, 0.30f}, 0.18f);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
}

void InteractableBuilder::drawNote(SDL_Renderer* renderer, const Interactable& it, const SDL_FRect& body, bool near) const{
    (void)it;
    if(!m_painter) return;
    const float cx = body.x + body.w * 0.5f;
    const float feet = body.y + body.h - 64.0f;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    m_painter->shade(cx, feet + 1.0f, 46.0f, 8.0f, 0.4f);
    // a folded paper note on the floor, a little crooked, with scribbled lines and a red mark
    const SDL_FPoint paper[4] = {{cx - 17.0f, feet - 4.0f}, {cx + 15.0f, feet - 9.0f}, {cx + 18.0f, feet + 1.0f}, {cx - 15.0f, feet + 3.0f}};
    fillPoly(renderer, paper, 4, fcol(238, 230, 210));
    SDL_SetRenderDrawColor(renderer, 120, 100, 90, 200);
    SDL_RenderLine(renderer, cx - 12.0f, feet - 3.0f, cx + 10.0f, feet - 6.0f);
    SDL_RenderLine(renderer, cx - 12.0f, feet,        cx + 6.0f,  feet - 2.5f);
    fillCircle(renderer, cx + 11.0f, feet - 1.0f, 2.0f, fcol(204, 48, 56));
    if(near) m_painter->glow(cx, feet - 4.0f, 90.0f, 36.0f, MenuKit::Rgb{1.0f, 0.55f, 0.35f}, 0.45f);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
}


// ---- Oreomon & Noobeta + Pisuke: the side quest -------------------------------------------------------------------------
// A line written as "NAME::text" is shown under that name instead of the interactable's own speaker (two characters, one bubble).
namespace {
    void splitSpeaker(const std::string& page, std::string& speaker, std::string& text){
        const size_t k = page.find("::");
        bool ok = (k != std::string::npos && k > 0 && k <= 16);
        for(size_t i = 0; ok && i < k; ++i){ const char c = page[i]; ok = (c >= 'A' && c <= 'Z') || c == '_'; }
        if(ok){ speaker = page.substr(0, k); text = page.substr(k + 2); }
        else  { speaker.clear(); text = page; }
    }
    std::string pageText(const std::string& page){ std::string sp, t; splitSpeaker(page, sp, t); return t; }

    // the quest picks one level AHEAD of the current one that holds a J line (see pisukeLevelExists in PlayerData.h)
    int pickPisukeLevel(int current){
        int cand[LAST_LEVEL + 1]; int n = 0;
        for(int l = current + 1; l <= LAST_LEVEL; ++l) if(pisukeLevelExists(l)) cand[n++] = l;
        if(n == 0) return -1;
        const int pick = cand[SDL_rand(n)];
        SDL_Log("Pisuke quest accepted: Pisuke waits in level %d", pick);   // (logcat: tag SDL)
        return pick;
    }

    // Oreomon & Noobeta, depending on where the quest stands. `choice` = the last page offers ACCEPT / DENY.
    std::vector<std::string> oreomonLines(bool& choice){
        choice = false;
        switch(PlayerDetail::getInstance().getPisukeQuest()){
            case PisukeQuest::ACCEPTED:
                return {
                        "NOOBETA::Any sign of Pisuke? ...Is he okay? Don't tell me if he's not okay.",
                        "OREOMON::Keep going, friend. He's somewhere further ahead. He's counting on you."
                };
            case PisukeQuest::RESCUED:
                return {
                        "NOOBETA::Pisuke came back!! He's fine! He's already eating our snacks!",
                        "OREOMON::Thank you, friend. We owe you big. Anything we have is yours. ...Well, not the snacks."
                };
            case PisukeQuest::FAILED:
                return {
                        "NOOBETA::...You went past where he was, didn't you.",
                        "OREOMON::It's not your fault. Maybe we'll find him ourselves one day. With a LOT of courage."
                };
            case PisukeQuest::DENIED:
                choice = true;
                return {
                        "OREOMON::Oh, hey! Changed your mind about Pisuke?",
                        "NOOBETA::Please? I'll give you my last cookie. ...Okay half. Okay a quarter."
                };
            case PisukeQuest::NONE:
            default:
                choice = true;
                return {
                        "OREOMON::Yo! A traveler! Welcome, welcome. Nice day for a walk, huh?",
                        "OREOMON::Name's Oreomon. And this little guy hiding behind me is Noobeta.",
                        "NOOBETA::H-hi... please don't look at me. I'm having a very bad day.",
                        "OREOMON::He's scared of the dark, the cave, the bats, and mostly of walking. Anyway.",
                        "NOOBETA::Our friend Pisuke went exploring and never came back...",
                        "NOOBETA::I want to go look for him. I REALLY do. But my legs say no. They've been saying no for three hours.",
                        "OREOMON::We can't leave without him. And we can't go alone, not with those things roaming around.",
                        "OREOMON::You look like you can handle yourself. Will you help us find Pisuke?"
                };
        }
    }
    const char* const ACCEPT_LINES[2] = {
            "NOOBETA::Y-you will?! Thank you thank you thank you!!",
            "OREOMON::He's somewhere further ahead. When you find him, free him from whatever's holding him. We'll wait right here."
    };
    const char* const DENY_LINES[2] = {
            "NOOBETA::...Oh. O-okay. I understand. It's dangerous out there.",
            "OREOMON::No hard feelings. We'll be here if you change your mind."
    };

    // Pisuke does not speak: he only chirps ("pii", "pii-pii"). The gift is explained on a LAST_STAND page.
    std::vector<std::string> pisukeCaptiveLines(){
        return {
                "PISUKE::Pii! Pii-pii!!",
                "PISUKE::*He is frantically pointing at the enemies around his cage.*"
        };
    }
    std::vector<std::string> pisukeFreedLines(){
        return {
                "PISUKE::Pii...? Pii! Pii-pii!!",
                "PISUKE::Pii-pii, pii! *He nuzzles your hand, then presses a warm golden light into it.*",
                "LAST_STAND::A golden aura wraps your last heart. Once per level, a blow that would end you leaves you standing instead, and the aura shatters.",
                "PISUKE::Pii! *He waves a flipper and scurries home.*"
        };
    }
}


void InteractableBuilder::drawOreomon(SDL_Renderer* renderer, const Interactable& it, const SDL_FRect& body, bool near) const{
    (void)it;
    if(!m_painter) return;
    const float cx = body.x + body.w * 0.5f;
    const float feet = body.y + body.h - 64.0f;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    m_painter->shade(cx + 8.0f, feet + 2.0f, 190.0f, 22.0f, 0.55f);

    // ---- Oreomon: round, blue, white belly, red collar with a bell
    const float ox = cx - 30.0f;
    const float bob = std::sin(m_time * 2.4f) * 2.0f;
    const SDL_FColor blue = fcol(46, 132, 232), white = fcol(248, 248, 252);
    fillCircle(renderer, ox - 14.0f, feet - 6.0f, 9.0f, white);
    fillCircle(renderer, ox + 14.0f, feet - 6.0f, 9.0f, white);
    fillCircle(renderer, ox, feet - 46.0f + bob, 32.0f, blue);
    fillCircle(renderer, ox, feet - 42.0f + bob, 23.0f, white);
    fillRect(renderer, ox - 15.0f, feet - 40.0f + bob, 30.0f, 2.0f, fcol(196, 196, 210));
    fillCircle(renderer, ox - 33.0f, feet - 46.0f + bob, 8.0f, white);
    fillCircle(renderer, ox + 33.0f, feet - 46.0f + bob, 8.0f, white);
    const float hy = feet - 94.0f + bob;
    fillCircle(renderer, ox, hy, 30.0f, blue);
    fillCircle(renderer, ox, hy + 6.0f, 23.0f, white);
    const float blink = (std::fmod(m_time, 3.9f) > 3.75f) ? 0.2f : 1.0f;
    for(const float dx : {-9.0f, 9.0f}){
        fillCircle(renderer, ox + dx, hy - 8.0f, 8.0f * blink + 0.5f, white);
        fillCircle(renderer, ox + dx + 2.0f, hy - 8.0f, 3.0f * blink + 0.3f, fcol(20, 20, 40));
    }
    fillCircle(renderer, ox, hy + 1.0f, 4.5f, fcol(220, 40, 40));
    SDL_SetRenderDrawColor(renderer, 30, 30, 50, 255);
    SDL_RenderLine(renderer, ox, hy + 5.0f, ox, hy + 12.0f);
    SDL_RenderLine(renderer, ox - 9.0f, hy + 13.0f, ox + 9.0f, hy + 13.0f);
    for(const float sgn : {-1.0f, 1.0f}){
        SDL_RenderLine(renderer, ox + sgn * 26.0f, hy + 2.0f, ox + sgn * 12.0f, hy + 4.0f);
        SDL_RenderLine(renderer, ox + sgn * 26.0f, hy + 10.0f, ox + sgn * 12.0f, hy + 8.0f);
    }
    fillRect(renderer, ox - 22.0f, feet - 68.0f + bob, 44.0f, 6.0f, fcol(214, 40, 48));
    fillCircle(renderer, ox, feet - 60.0f + bob, 5.5f, fcol(255, 206, 60));

    // ---- Noobeta: a scared kid, trembling, sweat drop, round glasses
    const float nx = cx + 44.0f + std::sin(m_time * 30.0f) * 1.3f;
    fillRect(renderer, nx - 11.0f, feet - 18.0f, 8.0f, 16.0f, fcol(244, 210, 180));
    fillRect(renderer, nx + 3.0f,  feet - 18.0f, 8.0f, 16.0f, fcol(244, 210, 180));
    fillRect(renderer, nx - 13.0f, feet - 4.0f, 11.0f, 5.0f, fcol(36, 32, 48));
    fillRect(renderer, nx + 2.0f,  feet - 4.0f, 11.0f, 5.0f, fcol(36, 32, 48));
    fillRect(renderer, nx - 13.0f, feet - 32.0f, 26.0f, 15.0f, fcol(52, 88, 170));
    fillRect(renderer, nx - 14.0f, feet - 66.0f, 28.0f, 35.0f, fcol(250, 214, 70));
    fillRect(renderer, nx - 14.0f, feet - 52.0f, 28.0f, 4.0f, fcol(224, 120, 60));
    fillRect(renderer, nx - 20.0f, feet - 64.0f, 6.0f, 22.0f, fcol(244, 210, 180));
    fillRect(renderer, nx + 14.0f, feet - 64.0f, 6.0f, 22.0f, fcol(244, 210, 180));
    fillCircle(renderer, nx, feet - 86.0f, 17.5f, fcol(24, 22, 32));
    fillCircle(renderer, nx, feet - 80.0f, 16.0f, fcol(244, 210, 180));
    for(const float dx : {-7.0f, 7.0f}){
        fillCircle(renderer, nx + dx, feet - 80.0f, 7.5f, fcol(40, 40, 60));
        fillCircle(renderer, nx + dx, feet - 80.0f, 6.0f, white);
        fillCircle(renderer, nx + dx - 1.0f, feet - 80.0f, 2.2f, fcol(20, 20, 40));
    }
    SDL_SetRenderDrawColor(renderer, 120, 60, 50, 255);
    SDL_RenderLine(renderer, nx - 5.0f, feet - 70.0f, nx - 2.0f, feet - 72.0f);
    SDL_RenderLine(renderer, nx - 2.0f, feet - 72.0f, nx + 2.0f, feet - 70.0f);
    SDL_RenderLine(renderer, nx + 2.0f, feet - 70.0f, nx + 5.0f, feet - 72.0f);
    const float dropY = feet - 96.0f + std::fmod(m_time * 22.0f, 26.0f);
    fillCircle(renderer, nx + 20.0f, dropY, 3.0f, fcol(130, 200, 255, 0.85f));

    if(near) m_painter->glow(cx, feet - 70.0f, 260.0f, 200.0f, MenuKit::Rgb{0.40f, 0.70f, 1.0f}, 0.16f);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
}

void InteractableBuilder::drawPisuke(SDL_Renderer* renderer, const Interactable& it, const SDL_FRect& body, bool near) const{
    if(!m_painter) return;
    const float a = it.leaving ? std::max(0.0f, 1.0f - it.leaveT / 1.5f) : 1.0f;
    const float cx = body.x + body.w * 0.5f + (it.leaving ? it.leaveT * 240.0f : 0.0f);
    const float feet = body.y + body.h - 64.0f;
    const float bob = it.leaving ? std::fabs(std::sin(m_time * 14.0f)) * 6.0f : std::sin(m_time * 2.0f) * 1.5f;
    const float t = m_time;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    m_painter->shade(cx, feet + 2.0f, 100.0f, 16.0f, 0.5f * a);

    // Pisuke: the little long-necked plesiosaur (Futabasaurus) Noobeta hatched. Warm tan, pale belly, big friendly eyes.
    const SDL_FColor tan = fcol(226, 182, 104, a), tanDark = fcol(176, 130, 70, a), belly = fcol(250, 232, 184, a), spot = fcol(190, 142, 78, a);
    const float by = feet - 24.0f - bob;                      // body centre

    // tail (a tapering point behind the body), then the flippers
    const SDL_FPoint tail[3] = {{cx - 14.0f, by - 6.0f}, {cx - 14.0f, by + 8.0f}, {cx - 50.0f, by + 12.0f + std::sin(t * 3.0f) * 3.0f}};
    fillPoly(renderer, tail, 3, tanDark);
    const float paddle = std::sin(t * (it.leaving ? 14.0f : 2.4f)) * 4.0f;
    const SDL_FPoint flipB[3] = {{cx - 14.0f, by + 12.0f}, {cx - 2.0f, by + 14.0f}, {cx - 24.0f, by + 30.0f + paddle}};
    const SDL_FPoint flipF[3] = {{cx + 8.0f, by + 12.0f}, {cx + 20.0f, by + 12.0f}, {cx + 26.0f, by + 30.0f - paddle}};
    fillPoly(renderer, flipB, 3, tanDark);
    fillPoly(renderer, flipF, 3, tanDark);

    // body: a rounded barrel with a pale belly and a few spots on the back
    fillCircle(renderer, cx - 6.0f, by, 24.0f, tan);
    fillCircle(renderer, cx + 12.0f, by + 2.0f, 20.0f, tan);
    fillCircle(renderer, cx + 2.0f, by + 8.0f, 16.0f, belly);
    fillCircle(renderer, cx - 14.0f, by - 12.0f, 3.5f, spot);
    fillCircle(renderer, cx - 2.0f, by - 17.0f, 3.0f, spot);
    fillCircle(renderer, cx + 10.0f, by - 13.0f, 2.6f, spot);

    // long neck curving up and forward with a slow sway; each ring is smaller toward the head
    const float sway = std::sin(t * 1.6f) * 3.0f;
    float nx = cx + 22.0f, ny = by - 8.0f;
    for(int i = 0; i < 7; ++i){
        const float k = (float)i / 6.0f;
        nx = cx + 22.0f + k * 14.0f + sway * k;
        ny = by - 8.0f - k * 56.0f;
        fillCircle(renderer, nx, ny, 11.0f - 4.5f * k, tan);
    }
    // head: round with a short snout and one big friendly eye
    const float hx = nx + 4.0f, hy = ny - 2.0f;
    fillCircle(renderer, hx, hy, 11.0f, tan);
    fillCircle(renderer, hx + 9.0f, hy + 3.0f, 6.5f, tan);
    const float blink = (std::fmod(t, 3.3f) > 3.18f) ? 0.2f : 1.0f;
    const float eyeR = (it.freed ? 4.4f : 5.2f) * blink + 0.4f;
    fillCircle(renderer, hx + 2.0f, hy - 2.0f, eyeR, fcol(255, 255, 255, a));
    fillCircle(renderer, hx + 3.2f, hy - 1.6f, eyeR * 0.55f, fcol(24, 20, 36, a));
    SDL_SetRenderDrawColor(renderer, 90, 56, 36, (Uint8)(255.0f * a));
    if(it.freed){ SDL_RenderLine(renderer, hx + 6.0f, hy + 8.0f, hx + 12.0f, hy + 7.0f); SDL_RenderLine(renderer, hx + 12.0f, hy + 7.0f, hx + 15.0f, hy + 4.0f); }   // a happy smile
    else        { SDL_RenderLine(renderer, hx + 6.0f, hy + 7.0f, hx + 12.0f, hy + 8.0f); }                                                                          // a worried line

    // the cage (gone once his guards are dead)
    if(!it.freed && !it.leaving){
        const SDL_FColor bar = fcol(44, 40, 62, 0.92f);
        for(int i = 0; i < 8; ++i) fillRect(renderer, cx - 44.0f + (float)i * 12.0f, feet - 118.0f, 4.0f, 120.0f, bar);
        fillRect(renderer, cx - 48.0f, feet - 122.0f, 100.0f, 6.0f, bar);
        fillRect(renderer, cx - 48.0f, feet - 2.0f, 100.0f, 6.0f, bar);
        const float danger = 0.5f + 0.5f * std::sin(t * 4.0f);
        if(m_pisukeGuarded) m_painter->glow(cx, feet - 56.0f, 170.0f, 170.0f, MenuKit::Rgb{1.0f, 0.25f, 0.25f}, 0.14f + 0.12f * danger);
    } else if(!it.leaving){
        m_painter->glow(cx, feet - 56.0f, 190.0f, 190.0f, MenuKit::Rgb{1.0f, 0.85f, 0.45f}, 0.28f);
    }
    if(near && !it.leaving) m_painter->glow(cx, feet - 56.0f, 220.0f, 220.0f, MenuKit::Rgb{1.0f, 0.75f, 0.45f}, 0.10f);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
}

bool InteractableBuilder::isChoicePending() const{
    if(m_active < 0 || m_active >= (int)m_interactables.size()) return false;
    const Interactable& it = m_interactables[m_active];
    return it.choice && !it.lines.empty() && m_page == (int)it.lines.size() - 1 && m_shown >= (float)fullLength();
}

void InteractableBuilder::selectChoice(int dir){
    if(dir != 0 && dir != m_choiceDir && isChoicePending()) m_choiceSel = dir < 0 ? 0 : 1;
    m_choiceDir = dir;
}

void InteractableBuilder::setPisukeGuarded(bool guarded){
    m_pisukeGuarded = guarded;
    if(guarded) return;
    for(Interactable& it : m_interactables){
        if(!it.isPisuke || it.freed) continue;
        it.freed = true;              // every guard is dead: the cage opens
        const float cx = it.x + it.w * 0.5f, cy = it.y + it.h * 0.5f;
        burstFx(m_worldFx, cx, cy, 36, 80.0f, 300.0f, 0.5f, 1.2f, 6.0f, 12.0f, Fx::SPARK, 2.4f, 0.0f);
        ringFx(m_worldFx, cx, cy, 300.0f, 0.8f);
    }
}

// the last page was confirmed: the answer becomes the next page(s)
void InteractableBuilder::resolveChoice(int idx){
    Interactable& it = m_interactables[idx];
    PlayerDetail& pd = PlayerDetail::getInstance();
    if(m_choiceSel == 0){
        const int lvl = pickPisukeLevel(m_level);
        if(lvl < 0){
            it.lines.push_back("OREOMON::...Hm. Actually, I think he's already far behind us. Never mind. Thanks anyway!");
        } else {
            pd.acceptPisukeQuest(lvl);
            it.lines.push_back(ACCEPT_LINES[0]);
            it.lines.push_back(ACCEPT_LINES[1]);
        }
    } else {
        pd.denyPisukeQuest();
        it.lines.push_back(DENY_LINES[0]);
        it.lines.push_back(DENY_LINES[1]);
    }
    it.choice = false;
    ++m_page;
    m_shown = 0.0f;
    m_linesKey = -1;
    ensureLayout();
    pageBurst(it);
    ringFx(m_screenFx, MenuKit::SCREEN_W * 0.5f, BUB_TOP + m_boxH * 0.5f, 700.0f, 0.6f, 0.7f);
}

InteractableBuilder::~InteractableBuilder() = default;   // labels free their textures themselves

// The merchant's body (see drawMerchant): centred on the trigger area, 128 px tall, standing 64 px above its bottom edge.
InteractableBuilder::MerchantHit InteractableBuilder::hitMerchant(const SDL_FRect& melee, bool meleeActive, int attackId, SDL_FRect& outBody){
    if(!meleeActive) return MerchantHit::NONE;
    for(int i = 0; i < (int)m_interactables.size(); ++i){
        Interactable& it = m_interactables[i];
        if(!it.isMerchant || it.lastHitAttackId == attackId) continue;
        const float cx = it.x + it.w * 0.5f, feet = it.y + it.h - 64.0f;
        const SDL_FRect hurt{cx - 45.0f, feet - 128.0f, 90.0f, 128.0f};
        if(!overlaps(melee, hurt)) continue;
        it.lastHitAttackId = attackId;
        outBody = hurt;
        if(++it.hits < MERCHANT_ANGER_HITS) return MerchantHit::HIT;
        if(m_active == i) closeDialog();
        m_interactables.erase(m_interactables.begin() + i);
        if(m_active > i) --m_active;
        m_shopRequested = false;
        return MerchantHit::ANGERED;
    }
    return MerchantHit::NONE;
}

void InteractableBuilder::init(const std::vector<Interactable>& interactables, int level){
    m_interactables.clear();
    m_level = level;
    m_choiceSel = 0;
    m_choiceDir = 0;
    m_pisukeGuarded = true;
    for(const Interactable& it : interactables){
        // the hidden Merchant boss was beaten: the shopkeeper is gone from every level (he gave you everything)
        if(it.isMerchant && PlayerDetail::getInstance().isMerchantDefeated()) continue;
        if(it.isPisuke){   // the captive only exists in the level the accepted quest picked
            if(PlayerDetail::getInstance().getPisukeQuest() != PisukeQuest::ACCEPTED ||
               level != PlayerDetail::getInstance().getPisukeLevel()) continue;
        }
        if(it.isAsuka){
            // Thursday: Asuka herself (dialogue by how many different Thursdays you have met her). Any other day: her note.
            const DayInfo d = today();
            const AsukaSave sv = loadAsuka();
            Interactable a = it;
            if(d.weekday == 4){
                const bool metToday = (sv.lastDay == d.dayKey);
                a.speaker = "THURSDAY_GIRL";
                a.lines = asukaLines(metToday ? sv.count : sv.count + 1, metToday);
            } else {
                a.isAsuka = false;
                a.isNote = true;
                a.speaker = "NOTE";
                a.lines = noteLines(d.weekday, sv.count);
            }
            m_interactables.push_back(std::move(a));
            continue;
        }
        m_interactables.push_back(it);
    }
    m_worldFx.clear();
    m_screenFx.clear();
    m_shopRequested = false;
    closeDialog();
}

void InteractableBuilder::closeDialog(){
    m_active = -1;
    m_page = 0;
    m_shown = 0.0f;
    m_open = 0.0f;
    m_lines.clear();
    m_linesKey = -1;
    m_totalBytes = 0;
    m_nameLabel.reset();
    m_nameKey = -1;
    m_nameStr.clear();
}

// =============================================================================================
// resources + text layout
// =============================================================================================
void InteractableBuilder::ensureResources(SDL_Renderer* renderer){
    if(!m_menuFont) m_menuFont = std::make_unique<MenuFont>(BODY_SIZE);
    if(!m_painter)  m_painter  = std::make_unique<MenuPainter>(renderer);
}

// greedy word wrap on the real font metrics. Over-long words are broken between UTF-8 characters.
std::vector<std::string> InteractableBuilder::wrapText(const std::string& text, int maxW){
    std::vector<std::string> out;
    auto width = [&](const std::string& s){ int w = 0, h = 0; m_menuFont->measure(s.c_str(), BODY_SIZE, w, h); return w; };

    std::string cur;
    size_t pos = 0;
    while(pos <= text.size()){
        size_t sp = text.find(' ', pos);
        if(sp == std::string::npos) sp = text.size();
        const std::string word = text.substr(pos, sp - pos);
        pos = sp + 1;
        if(word.empty()) continue;

        const std::string cand = cur.empty() ? word : cur + " " + word;
        if(width(cand) <= maxW){ cur = cand; continue; }
        if(!cur.empty()){ out.push_back(cur); cur.clear(); }
        if(width(word) <= maxW){ cur = word; continue; }

        std::string piece;                                   // a single word wider than the bubble
        for(size_t k = 0; k < word.size();){
            size_t n = 1;
            while(k + n < word.size() && isContinuationByte((unsigned char)word[k + n])) ++n;
            std::string next = piece + word.substr(k, n);
            if(!piece.empty() && width(next) > maxW){ out.push_back(piece); next = word.substr(k, n); }
            piece = next;
            k += n;
        }
        cur = piece;
    }
    if(!cur.empty()) out.push_back(cur);
    if(out.empty()) out.push_back("");
    return out;
}

void InteractableBuilder::ensureLayout(){
    if(m_active < 0) return;
    const auto& pages = m_interactables[m_active].lines;
    if(m_page < 0 || m_page >= (int)pages.size()) return;
    const int key = m_active * 1000 + m_page;
    if(key == m_linesKey) return;

    if(!m_menuFont) m_menuFont = std::make_unique<MenuFont>(BODY_SIZE);
    m_linesKey = key;
    m_lines.clear();
    m_totalBytes = 0;

    int w = 0, h = 0;
    if(m_menuFont->measure("Ag", BODY_SIZE, w, h)) m_lineH = (float)h + 10.0f;

    std::vector<std::string> wrapped;
    if(m_menuFont->ok()) wrapped = wrapText(pageText(pages[m_page]), (int)(BUB_W - 2.0f * BUB_PAD_X));
    else                 wrapped.push_back(pageText(pages[m_page]));

    for(const auto& s : wrapped){
        LineTex lt;
        lt.text = s;
        int lw = 0, lh = 0;
        m_menuFont->measure(s.c_str(), BODY_SIZE, lw, lh);
        lt.fullW = (float)lw;
        m_totalBytes += (int)s.size();
        m_lines.push_back(std::move(lt));
    }
}

int InteractableBuilder::fullLength() const{
    if(m_active < 0) return 0;
    const auto& pages = m_interactables[m_active].lines;
    if(m_page < 0 || m_page >= (int)pages.size()) return 0;
    if(m_linesKey == m_active * 1000 + m_page) return m_totalBytes;
    return (int)pageText(pages[m_page]).size();
}

float InteractableBuilder::targetBoxHeight() const{
    const float rows = (float)std::max<size_t>(m_lines.size(), 2);
    return NAME_ROW_H + rows * m_lineH + BUB_PAD_BOTTOM + (isChoicePending() ? 56.0f : 0.0f);
}

// =============================================================================================
// light motes, sparks, shock rings
// =============================================================================================
void InteractableBuilder::addFx(std::vector<Fx>& v, const Fx& f){
    if(v.size() < MAX_FX) v.push_back(f);
}

void InteractableBuilder::burstFx(std::vector<Fx>& v, float x, float y, int count, float speedMin, float speedMax,
                                  float lifeMin, float lifeMax, float sizeMin, float sizeMax, Fx::Kind kind,
                                  float drag, float gravity, float up){
    for(int i = 0; i < count; ++i){
        const float ang = frand(0.0f, 6.2831853f);
        const float sp = frand(speedMin, speedMax);
        Fx f;
        f.kind = kind;
        f.x = x; f.y = y;
        f.vx = std::cos(ang) * sp;
        f.vy = std::sin(ang) * sp - up;
        f.life = frand(lifeMin, lifeMax);
        f.size = frand(sizeMin, sizeMax);
        f.drag = drag; f.gravity = gravity;
        f.swayAmp = frand(3.0f, 9.0f); f.swayFreq = frand(1.2f, 2.6f); f.phase = frand(0.0f, 6.28f);
        f.hot = frand(0.3f, 0.8f);
        addFx(v, f);
    }
}

void InteractableBuilder::ringFx(std::vector<Fx>& v, float x, float y, float diameter, float life, float a){
    Fx f;
    f.kind = Fx::RING;
    f.x = x; f.y = y;
    f.size = diameter; f.life = life; f.a = a;
    addFx(v, f);
}

void InteractableBuilder::updateFx(std::vector<Fx>& v, float dt){
    for(size_t i = 0; i < v.size();){
        Fx& f = v[i];
        f.age += dt;
        if(f.age >= f.life){ f = v.back(); v.pop_back(); continue; }
        if(f.drag > 0.0f){ const float k = std::exp(-f.drag * dt); f.vx *= k; f.vy *= k; }
        f.vy += f.gravity * dt;
        f.x += f.vx * dt;
        f.y += f.vy * dt;
        ++i;
    }
}

// everything is tinted from the live menu theme each frame, so the light shifts colour with the main menu
void InteractableBuilder::renderFx(const std::vector<Fx>& v, float offX, float offY) const{
    if(!m_painter) return;
    const MenuTheme& th = MenuTheme::get();
    for(const Fx& f : v){
        const float t = f.age / f.life;
        float px = f.x - offX;
        const float py = f.y - offY;
        switch(f.kind){
            case Fx::MOTE: {
                const float env = t < 0.2f ? smooth(t / 0.2f) : smooth((1.0f - t) / 0.8f);
                px += std::sin(f.phase + f.age * f.swayFreq) * f.swayAmp;
                const Rgb c = mix(th.mote(), WHITE, f.hot);
                m_painter->glow(px, py, f.size * 4.2f, f.size * 4.2f, c, env * 0.42f * f.a);
                m_painter->glow(px, py, f.size * 1.5f, f.size * 1.5f, mix(c, WHITE, 0.55f), env * 0.95f * f.a);
            } break;
            case Fx::SPARK: {
                const float env = (1.0f - t) * (1.0f - t);
                const float s = f.size * (1.0f - 0.55f * t);
                m_painter->glow(px, py, s * 3.4f, s * 3.4f, th.accent(), env * 0.55f * f.a);
                m_painter->glow(px, py, s * 1.2f, s * 1.2f, WHITE, env * 0.95f * f.a);
            } break;
            case Fx::RING: {
                const float e = 1.0f - (1.0f - t) * (1.0f - t);          // ease out
                const float half = f.size * 0.5f * e;
                m_painter->diamondOutline(px, py, half, 2.0f + 2.0f * (1.0f - t), th.accent(),
                                          (1.0f - t) * (1.0f - t) * 0.8f * f.a);
            } break;
        }
    }
}

// every interactable gives off rising light: a little when idle, more when you are near, a lot while it is talking
void InteractableBuilder::emitWorldMotes(float dt, const SDL_FRect& view){
    for(int i = 0; i < (int)m_interactables.size(); ++i){
        Interactable& it = m_interactables[i];
        if(!overlaps(SDL_FRect{it.x, it.y, it.w, it.h}, view)) continue;
        const float rate = (i == m_active) ? 36.0f : (it.inRange ? 22.0f : 8.0f);
        it.emitAcc = std::min(it.emitAcc + rate * dt, 6.0f);
        while(it.emitAcc >= 1.0f){
            it.emitAcc -= 1.0f;
            Fx f;
            f.kind = Fx::MOTE;
            f.x = it.x + frand(0.0f, it.w);
            f.y = it.y + it.h * frand(0.3f, 1.0f);
            f.vx = frand(-6.0f, 6.0f);
            f.vy = -frand(22.0f, 60.0f);
            f.swayAmp = frand(5.0f, 16.0f);
            f.swayFreq = frand(1.2f, 2.6f);
            f.phase = frand(0.0f, 6.283f);
            f.life = frand(1.8f, 3.4f);
            f.size = frand(5.0f, 12.0f);
            f.hot = frand(0.2f, 0.7f);
            if(frand(0.0f, 1.0f) < 0.18f){               // now and then a big soft bokeh
                f.size = frand(14.0f, 22.0f);
                f.a = 0.35f;
                f.life = frand(2.6f, 4.2f);
                f.vy *= 0.6f;
            }
            addFx(m_worldFx, f);
        }
    }
}

// light drifting up off the top and bottom edge of the open bubble
void InteractableBuilder::emitBubbleMotes(float dt){
    m_bubbleEmit = std::min(m_bubbleEmit + 26.0f * dt, 6.0f);
    const float cx = MenuKit::SCREEN_W * 0.5f;
    while(m_bubbleEmit >= 1.0f){
        m_bubbleEmit -= 1.0f;
        Fx f;
        f.kind = Fx::MOTE;
        f.x = cx + frand(-BUB_W * 0.5f - 20.0f, BUB_W * 0.5f + 20.0f);
        f.y = BUB_TOP + (frand(0.0f, 1.0f) < 0.5f ? 0.0f : m_boxH);
        f.vx = frand(-8.0f, 8.0f);
        f.vy = -frand(14.0f, 40.0f);
        f.swayAmp = frand(4.0f, 10.0f);
        f.swayFreq = frand(1.2f, 2.4f);
        f.phase = frand(0.0f, 6.283f);
        f.life = frand(1.6f, 3.0f);
        f.size = frand(4.0f, 9.0f);
        f.hot = 0.5f;
        f.a = 0.7f;
        addFx(m_screenFx, f);
    }
}

void InteractableBuilder::openedBurst(const Interactable& it){
    const float cx = it.x + it.w * 0.5f, cy = it.y + it.h * 0.45f;
    burstFx(m_worldFx, cx, cy, 30, 70.0f, 270.0f, 0.45f, 1.1f, 6.0f, 11.0f, Fx::SPARK, 2.6f, 0.0f);
    burstFx(m_worldFx, cx, cy, 16, 25.0f, 90.0f, 1.0f, 2.0f, 6.0f, 13.0f, Fx::MOTE, 1.2f, 0.0f, 40.0f);
    ringFx(m_worldFx, cx, it.y + it.h * 0.8f, 260.0f, 0.75f);
    ringFx(m_worldFx, cx, cy, 140.0f, 0.5f, 0.8f);

    // the bubble opens in a spray of light along its top edge
    const float sx = MenuKit::SCREEN_W * 0.5f;
    for(int i = 0; i < 34; ++i){
        Fx f;
        f.kind = Fx::SPARK;
        f.x = sx + frand(-BUB_W * 0.5f, BUB_W * 0.5f);
        f.y = BUB_TOP + frand(0.0f, 20.0f);
        f.vx = frand(-30.0f, 30.0f);
        f.vy = -frand(20.0f, 110.0f);
        f.life = frand(0.5f, 1.1f);
        f.size = frand(5.0f, 10.0f);
        f.drag = 2.0f;
        f.a = 0.9f;
        addFx(m_screenFx, f);
    }
    ringFx(m_screenFx, sx, BUB_TOP + 80.0f, 900.0f, 0.8f, 0.6f);
}

void InteractableBuilder::pageBurst(const Interactable& it){
    burstFx(m_worldFx, it.x + it.w * 0.5f, it.y + it.h * 0.4f, 10, 50.0f, 170.0f, 0.4f, 0.8f, 5.0f, 9.0f, Fx::SPARK, 2.8f, 0.0f);
    const float sx = MenuKit::SCREEN_W * 0.5f;
    for(int i = 0; i < 12; ++i){
        Fx f;
        f.kind = Fx::SPARK;
        f.x = sx + frand(-60.0f, 60.0f);
        f.y = BUB_TOP + m_boxH - 20.0f;
        f.vx = frand(-70.0f, 70.0f);
        f.vy = -frand(20.0f, 90.0f);
        f.life = frand(0.4f, 0.8f);
        f.size = frand(4.0f, 8.0f);
        f.drag = 2.4f;
        addFx(m_screenFx, f);
    }
}

void InteractableBuilder::closedBurst(const Interactable& it){
    const float cx = it.x + it.w * 0.5f, cy = it.y + it.h * 0.5f;
    burstFx(m_worldFx, cx, cy, 24, 20.0f, 80.0f, 1.2f, 2.2f, 6.0f, 13.0f, Fx::MOTE, 1.0f, 0.0f, 70.0f);
    ringFx(m_worldFx, cx, cy, 180.0f, 0.6f, 0.7f);
    // the bubble dissolves into light
    const float sx = MenuKit::SCREEN_W * 0.5f;
    for(int i = 0; i < 28; ++i){
        Fx f;
        f.kind = Fx::MOTE;
        f.x = sx + frand(-BUB_W * 0.5f, BUB_W * 0.5f);
        f.y = BUB_TOP + frand(0.0f, m_boxH);
        f.vx = frand(-10.0f, 10.0f);
        f.vy = -frand(30.0f, 90.0f);
        f.swayAmp = frand(4.0f, 10.0f); f.swayFreq = frand(1.2f, 2.4f); f.phase = frand(0.0f, 6.28f);
        f.life = frand(0.8f, 1.6f);
        f.size = frand(5.0f, 10.0f);
        f.hot = 0.6f;
        addFx(m_screenFx, f);
    }
}

// =============================================================================================
// update / interact
// =============================================================================================
void InteractableBuilder::addRelic(int id, const SDL_FRect& area, const std::string& speaker, const std::vector<std::string>& lines){
    m_interactables.emplace_back(area.x, area.y, area.w, area.h, speaker, lines);
    m_interactables.back().isRelic = true;
    m_interactables.back().relicId = id;
}

void InteractableBuilder::removeRelic(int id){
    for(int i = 0; i < (int)m_interactables.size(); ++i){
        if(!m_interactables[i].isRelic || m_interactables[i].relicId != id) continue;
        if(m_active == i) closeDialog();
        else if(m_active > i) --m_active;
        m_interactables.erase(m_interactables.begin() + i);
        return;
    }
}

void InteractableBuilder::update(float dt, const SDL_FRect& player){
    m_time += dt;
    if(!m_interactables.empty()) MenuTheme::get().update(dt);   // in game nothing else ticks the menu colour cycle + heartbeat

    for(auto& it : m_interactables)
        it.inRange = !it.leaving && overlaps(player, SDL_FRect{it.x, it.y, it.w, it.h});

    if(m_active >= 0){
        ensureLayout();
        const int len = fullLength();
        if(m_shown < (float)len) m_shown = std::min((float)len, m_shown + CHARS_PER_SEC * dt);
        m_open = approach(m_open, 1.0f, 9.0f, dt);
        m_boxH = approach(m_boxH, targetBoxHeight(), 12.0f, dt);
        emitBubbleMotes(dt);
    }

    const SDL_FRect cam = Camera::getInstance().getCamera();
    const SDL_FRect view{cam.x - 160.0f, cam.y - 160.0f,
                         (float)GameData::getInstance().getWinWidth() + 320.0f,
                         (float)GameData::getInstance().getWinHeight() + 320.0f};
    // rescued Pisuke runs off and is removed once he has faded
    for(size_t i = 0; i < m_interactables.size();){
        Interactable& it = m_interactables[i];
        if(it.leaving){
            it.leaveT += dt;
            if(it.leaveT > 1.6f && m_active < 0){ m_interactables.erase(m_interactables.begin() + (long)i); continue; }
        }
        ++i;
    }
    emitWorldMotes(dt, view);
    updateFx(m_worldFx, dt);
    updateFx(m_screenFx, dt);
}

bool InteractableBuilder::interact(){
    if(m_active < 0){
        for(int i = 0; i < (int)m_interactables.size(); ++i){
            if(!m_interactables[i].inRange) continue;
            if(m_interactables[i].isMerchant){          // the trader opens the shop instead of talking
                m_shopRequested = true;
                openedBurst(m_interactables[i]);
                return true;
            }
            if(m_interactables[i].isQuestGiver) m_interactables[i].lines = oreomonLines(m_interactables[i].choice);
            if(m_interactables[i].isPisuke) m_interactables[i].lines = m_interactables[i].freed ? pisukeFreedLines() : pisukeCaptiveLines();
            if(m_interactables[i].lines.empty()) continue;
            if(m_interactables[i].isAsuka) commitAsukaVisit();
            m_choiceSel = 0;   // counts this Thursday once
            m_active = i;
            m_page = 0;
            m_shown = 0.0f;
            m_open = 0.0f;
            m_linesKey = -1;
            ensureLayout();
            m_boxH = targetBoxHeight();
            openedBurst(m_interactables[i]);
            return true;
        }
        return false;
    }
    ensureLayout();
    if(m_shown < (float)fullLength()){          // still typing -> finish the page instantly
        m_shown = (float)fullLength();
        return true;
    }
    const int idx = m_active;
    if(isChoicePending()){ resolveChoice(idx); return true; }
    ++m_page;
    if(m_page >= (int)m_interactables[idx].lines.size()){
        Interactable& done = m_interactables[idx];
        if(done.isPisuke && done.freed && !done.leaving){      // he thanked you: the gift is yours, he heads home
            PlayerDetail::getInstance().rescuePisuke();
            done.leaving = true;
            done.leaveT = 0.0f;
            burstFx(m_worldFx, done.x + done.w * 0.5f, done.y + done.h * 0.45f, 40, 80.0f, 300.0f, 0.5f, 1.2f, 6.0f, 12.0f, Fx::SPARK, 2.2f, 0.0f);
            ringFx(m_worldFx, done.x + done.w * 0.5f, done.y + done.h * 0.45f, 320.0f, 0.8f);
        }
        closedBurst(m_interactables[idx]);
        closeDialog();
    } else {
        m_shown = 0.0f;
        ensureLayout();
        pageBurst(m_interactables[idx]);
    }
    return true;
}

SDL_FRect InteractableBuilder::markerRect(const Interactable& it, int camX, int camY) const{
    const float bob = std::sin(m_time * 3.2f) * 5.0f;
    const float mw = 44.0f, mh = 52.0f;
    const float cx = it.x + it.w * 0.5f - (float)camX;
    const float cy = it.y - 40.0f + bob - (float)camY;
    return SDL_FRect{cx - mw * 0.5f, cy - mh * 0.5f, mw, mh};
}

bool InteractableBuilder::onPointerDown(float px, float py, int camX, int camY){
    if(m_active >= 0){
        if(isChoicePending()){                   // tap ACCEPT / DENY; a tap anywhere else does nothing
            for(int i = 0; i < 2; ++i){
                const SDL_FRect& b = m_optRect[i];
                if(px >= b.x && px <= b.x + b.w && py >= b.y && py <= b.y + b.h){ m_choiceSel = i; return interact(); }
            }
            return true;
        }
        return interact();                       // any tap while a dialog is open advances it
    }
    for(const auto& it : m_interactables){
        if(!it.inRange) continue;
        SDL_FRect b = markerRect(it, camX, camY);
        b.x -= 24; b.y -= 24; b.w += 48; b.h += 48;   // generous touch target
        if(px >= b.x && px <= b.x + b.w && py >= b.y && py <= b.y + b.h) return interact();
    }
    return false;
}

// =============================================================================================
// render: world
// =============================================================================================
void InteractableBuilder::renderWorld(SDL_Renderer* renderer){
    if(m_interactables.empty()) return;
    ensureResources(renderer);
    if(!m_painter) return;
    const int camX = (int)std::round(Camera::getInstance().getCamera().x);
    const int camY = (int)std::round(Camera::getInstance().getCamera().y);
    const MenuTheme& th = MenuTheme::get();
    const float pulse = 0.85f + 0.30f * th.pulse();
    const SDL_FRect screen{-220.0f, -220.0f, (float)GameData::getInstance().getWinWidth() + 440.0f,
                           (float)GameData::getInstance().getWinHeight() + 440.0f};

    SDL_BlendMode prev = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(renderer, &prev);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    // 1) pools of light on the ground + the (faint) trigger area. Swap the placeholder for a sprite later.
    for(int i = 0; i < (int)m_interactables.size(); ++i){
        const auto& it = m_interactables[i];
        const SDL_FRect body{it.x - (float)camX, it.y - (float)camY, it.w, it.h};
        if(!overlaps(body, screen)) continue;
        const bool near = it.inRange || i == m_active;
        m_painter->glow(body.x + body.w * 0.5f, body.y + body.h, body.w * 1.9f + 60.0f, 90.0f,
                        th.core(), (near ? 0.55f : 0.28f) * pulse);
        m_painter->glow(body.x + body.w * 0.5f, body.y + body.h * 0.5f, body.w + 120.0f, body.h + 120.0f,
                        th.core(), near ? 0.20f : 0.08f);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        if(it.isMerchant){
            drawMerchant(renderer, it, body, near);
            continue;
        }
        if(it.isAsuka){
            drawAsuka(renderer, it, body, near);
            continue;
        }
        if(it.isQuestGiver){
            drawOreomon(renderer, it, body, near);
            continue;
        }
        if(it.isPisuke){
            drawPisuke(renderer, it, body, near);
            continue;
        }
        if(it.isNote){
            drawNote(renderer, it, body, near);
            continue;
        }
        if(it.isRelic) continue;                  // the monument sprite is the art
        SDL_SetRenderDrawColor(renderer, to8(th.core().r), to8(th.core().g), to8(th.core().b), to8(near ? 0.16f : 0.08f));
        SDL_RenderFillRect(renderer, &body);
        SDL_SetRenderDrawColor(renderer, to8(th.accent().r), to8(th.accent().g), to8(th.accent().b), to8(near ? 0.55f : 0.25f));
        SDL_RenderRect(renderer, &body);
    }

    // 2) rising light motes, sparks and shock rings
    renderFx(m_worldFx, (float)camX, (float)camY);

    // 3) the interact markers: a glowing diamond with orbiting lights when you are close
    for(int i = 0; i < (int)m_interactables.size(); ++i){
        const auto& it = m_interactables[i];
        if(i == m_active) continue;                  // no marker while talking to it
        const SDL_FRect mr = markerRect(it, camX, camY);
        if(!overlaps(mr, screen)) continue;
        const float mx = mr.x + mr.w * 0.5f, my = mr.y + mr.h * 0.5f;
        const float k = it.inRange ? 1.0f : 0.55f;

        m_painter->glow(mx, my, 130.0f, 130.0f, th.core(), 0.55f * k * pulse);
        if(it.inRange){
            for(int j = 0; j < 4; ++j){
                const float ang = m_time * 1.9f + (float)j * 1.5707963f;
                const float ox = std::cos(ang) * 32.0f, oy = std::sin(ang) * 13.0f;
                m_painter->glow(mx + ox, my + oy, 24.0f, 24.0f, th.accent(), 0.85f);
                m_painter->glow(mx + ox, my + oy, 9.0f, 9.0f, WHITE, 1.0f);
            }
        }
        const float s = it.inRange ? 19.0f : 14.0f;
        m_painter->diamond(mx, my, s + 6.0f, th.core(), 0.50f * k);
        m_painter->diamond(mx, my, s, mix(th.accent(), WHITE, 0.35f), 0.95f * k + 0.05f);
        m_painter->diamondOutline(mx, my, s + 9.0f, 2.0f, th.accent(), 0.60f * k);
    }
    SDL_SetRenderDrawBlendMode(renderer, prev);
}

// =============================================================================================
// render: the speech bubble (top of the screen, main-menu look)
// =============================================================================================
void InteractableBuilder::renderDialog(SDL_Renderer* renderer){
    if(m_active < 0) return;
    ensureResources(renderer);
    ensureLayout();
    if(!m_painter || !m_menuFont || !m_menuFont->ok()) return;

    const Interactable& it = m_interactables[m_active];
    const MenuTheme& th = MenuTheme::get();
    const int camX = (int)std::round(Camera::getInstance().getCamera().x);

    // speaker name (only changes with the interactable)
    std::string speakerName = it.speaker;
    if(m_page >= 0 && m_page < (int)it.lines.size()){
        std::string sp, txt;
        splitSpeaker(it.lines[m_page], sp, txt);
        if(!sp.empty()) speakerName = sp;
    }
    if(m_nameKey != m_active || m_nameStr != speakerName){
        std::string name = speakerName;
        std::replace(name.begin(), name.end(), '_', ' ');
        m_nameLabel.set(renderer, *m_menuFont, name.c_str(), NAME_SIZE);
        m_nameKey = m_active;
        m_nameStr = speakerName;
    }
    const bool choicePending = isChoicePending();

    const float cx = MenuKit::SCREEN_W * 0.5f;
    const float e = smooth(m_open);
    const float top = BUB_TOP - (1.0f - e) * 26.0f;        // slides down into place as it fades in
    const float h = m_boxH;
    const float lx = cx - BUB_W * 0.5f, rx = cx + BUB_W * 0.5f;

    // the typed-out part of each wrapped line (only the line being typed gets a new texture)
    const int shown = (int)m_shown;
    int before = 0;
    for(size_t i = 0; i < m_lines.size(); ++i){
        LineTex& lt = m_lines[i];
        int n = std::clamp(shown - before, 0, (int)lt.text.size());
        while(n > 0 && n < (int)lt.text.size() && isContinuationByte((unsigned char)lt.text[n])) --n;
        before += (int)lt.text.size();
        if(n == lt.bytes) continue;
        lt.bytes = n;
        if(!lt.label) lt.label = std::make_unique<MenuLabel>();
        if(n > 0) lt.label->set(renderer, *m_menuFont, lt.text.substr(0, n).c_str(), BODY_SIZE);
        else      lt.label->reset();
        if(n > 0 && n < (int)lt.text.size() && (++m_caretCount % 2) == 0){   // glitter at the typing caret
            Fx f;
            f.kind = Fx::SPARK;
            f.x = cx - lt.fullW * 0.5f + lt.label->w;
            f.y = top + NAME_ROW_H + 12.0f + ((float)i + 0.5f) * m_lineH;
            f.vx = frand(-14.0f, 14.0f);
            f.vy = -frand(10.0f, 40.0f);
            f.life = frand(0.35f, 0.7f);
            f.size = frand(4.0f, 8.0f);
            f.drag = 2.0f;
            f.a = 0.9f;
            addFx(m_screenFx, f);
        }
    }

    SDL_BlendMode prev = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(renderer, &prev);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    const float midY = top + h * 0.5f;
    const float pulse = th.pulse();

    // 1) soft black so the text reads over any level, then the core colour breathing at the top edge
    m_painter->shade(cx, midY, BUB_W + 460.0f, h + 320.0f, 0.80f * e);
    m_painter->shade(cx, midY, BUB_W + 160.0f, h + 120.0f, 0.60f * e);
    m_painter->glow(cx, top, BUB_W + 380.0f, 280.0f, th.core(), (0.20f + 0.12f * pulse) * e);
    m_painter->glow(cx, top + h, BUB_W + 120.0f, 100.0f, th.core(), 0.14f * e);

    // 2) drifting light, behind the text
    renderFx(m_screenFx, 0.0f, 0.0f);

    // 3) frame: fading lines top and bottom, a diamond on top, a small tail toward the speaker
    m_painter->fadeLine(lx - 70.0f, cx, top, th.accent(), 0.0f, 0.85f * e);
    m_painter->fadeLine(cx, rx + 70.0f, top, th.accent(), 0.85f * e, 0.0f);
    m_painter->fadeLine(lx - 30.0f, cx, top + h, th.accent(), 0.0f, 0.55f * e);
    m_painter->fadeLine(cx, rx + 30.0f, top + h, th.accent(), 0.55f * e, 0.0f);
    m_painter->diamond(cx, top, 6.0f, th.accent(), e);
    {
        const float sx = std::clamp(it.x + it.w * 0.5f - (float)camX, lx + 90.0f, rx - 90.0f);
        const MenuKit::Rgb& a = th.accent();
        const SDL_FColor c0{a.r, a.g, a.b, 0.80f * e};
        const SDL_FColor c1{a.r, a.g, a.b, 0.10f * e};
        const SDL_Vertex v[3] = {
                {{sx - 12.0f, top + h}, c0, {0, 0}},
                {{sx + 12.0f, top + h}, c0, {0, 0}},
                {{sx, top + h + 20.0f}, c1, {0, 0}},
        };
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_RenderGeometry(renderer, nullptr, v, 3, nullptr, 0);
    }

    // 4) speaker header, flanked like a main-menu title
    const float nameY = top + 34.0f;
    m_painter->flank(m_nameLabel, cx, nameY, 1.0f, 1.0f, e);
    m_painter->label(m_nameLabel, cx, nameY, 1.0f, th.accent(), e);
    m_painter->fadeLine(cx - 260.0f, cx, top + NAME_ROW_H, th.accent(), 0.0f, 0.35f * e);
    m_painter->fadeLine(cx, cx + 260.0f, top + NAME_ROW_H, th.accent(), 0.35f * e, 0.0f);

    // 5) the page, centred line by line (each line keeps its final position while it types out)
    const Rgb bodyColor = mix(WHITE, th.accent(), 0.16f);
    for(size_t i = 0; i < m_lines.size(); ++i){
        const LineTex& lt = m_lines[i];
        if(!lt.label || !lt.label->tex) continue;
        const float y = top + NAME_ROW_H + 12.0f + ((float)i + 0.5f) * m_lineH;
        m_painter->label(*lt.label, cx - lt.fullW * 0.5f, y, 1.0f, bodyColor, e, Align::LEFT);
    }

    // 6) footer: a pulsing diamond when the page is fully typed, page dots when there is more than one
    const float footY = top + h - 22.0f;
    if(choicePending){
        if(!m_optInit){
            m_optLabel[0].set(renderer, *m_menuFont, "ACCEPT", NAME_SIZE - 4);
            m_optLabel[1].set(renderer, *m_menuFont, "DENY", NAME_SIZE - 4);
            m_optInit = true;
        }
        const float oy = top + h - 44.0f;
        for(int i = 0; i < 2; ++i){
            const float ox = cx + (i == 0 ? -190.0f : 190.0f);
            const bool sel = (i == m_choiceSel);
            m_optRect[i] = SDL_FRect{ox - 130.0f, oy - 28.0f, 260.0f, 56.0f};
            if(sel){
                m_painter->glow(ox, oy, 300.0f, 84.0f, th.core(), 0.50f * e);
                m_painter->diamond(ox - 104.0f, oy, 7.0f, th.accent(), e);
                m_painter->diamond(ox + 104.0f, oy, 7.0f, th.accent(), e);
            }
            m_painter->label(m_optLabel[i], ox, oy, sel ? 1.0f : 0.85f, sel ? WHITE : th.dim(), e);
        }
    } else if(m_shown >= (float)fullLength()){
        const float blink = 0.55f + 0.45f * std::sin(m_time * 5.0f);
        const float by = footY + std::sin(m_time * 3.2f) * 3.0f;
        m_painter->glow(cx, by, 60.0f, 60.0f, th.core(), 0.5f * blink * e);
        m_painter->diamond(cx, by, 6.0f, th.accent(), blink * e);
    }
    const int pages = (int)it.lines.size();
    if(pages > 1){
        for(int p = 0; p < pages; ++p){
            const float px = rx - 40.0f - (float)(pages - 1 - p) * 20.0f;
            if(p == m_page) m_painter->diamond(px, footY, 5.0f, th.accent(), e);
            else            m_painter->diamondOutline(px, footY, 5.0f, 1.6f, th.dim(), 0.8f * e);
        }
    }
    SDL_SetRenderDrawBlendMode(renderer, prev);
}
