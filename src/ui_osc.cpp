#include "ui_osc.hpp"
#include <SDL2/SDL_ttf.h>
#include <sstream>

UiOsc::UiOsc() = default;
UiOsc::~UiOsc() {}

void UiOsc::init(SDL_Renderer* ren, const Config& cfg) {
    m_renderer = ren;
    m_cfg = cfg;
    if (TTF_Init() == 0) {
        // Default font load
    }
}

void UiOsc::init(SDL_Renderer* ren) {
    init(ren, Config{});
}

void UiOsc::render() {
    if (!m_visible || !m_renderer) return;

    SDL_Rect box{20, 20, 400, 120};
    SDL_SetRenderDrawColor(m_renderer, m_cfg.bg.r, m_cfg.bg.g, m_cfg.bg.b, m_cfg.bg.a);
    SDL_RenderFillRect(m_renderer, &box);

    SDL_Color txt = m_cfg.text;
    // Simple text render - real impl uses TTF_RenderText_Solid
    SDL_SetRenderDrawColor(m_renderer, txt.r, txt.g, txt.b, txt.a);
}