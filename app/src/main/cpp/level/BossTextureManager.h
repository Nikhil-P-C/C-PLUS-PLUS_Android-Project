//
// Created by LENOVO on 01-01-2027.
//
#pragma once
// One of these per boss that has art. It holds only the atlas pages the encounter needs:
// the current stage's pages, plus the next stage's (decoded on a worker thread before the switch).
#include <SDL3/SDL.h>
#include <future>
#include <map>
#include <string>
#include <vector>

class BossTextureManager {
public:
    explicit BossTextureManager(std::vector<std::string> pageFiles) : m_files(std::move(pageFiles)) {}
    ~BossTextureManager() { clear(); }
    BossTextureManager(const BossTextureManager&) = delete;
    BossTextureManager& operator=(const BossTextureManager&) = delete;

    // Call once a frame. Releases everything that is in neither list, then loads what is missing.
    void update(SDL_Renderer* r, const std::vector<int>& current, const std::vector<int>& upcoming);
    SDL_Texture* page(SDL_Renderer* r, int index);     // loads on the spot if it was not preloaded
    // a texture the boss repaints itself (procedural parts); freed together with the pages
    SDL_Texture* canvas(SDL_Renderer* r, int slot, int w, int h);
    void clear();
private:
    std::map<int, SDL_Texture*> m_canvases;
    void finishPending(SDL_Renderer* r);
    void upload(SDL_Renderer* r, int index, SDL_Surface* surface);
    std::vector<std::string> m_files;
    std::map<int, SDL_Texture*> m_textures;
    std::future<SDL_Surface*> m_pending;
    int m_pendingIndex = -1;
    size_t m_lastCount = 0;
};

