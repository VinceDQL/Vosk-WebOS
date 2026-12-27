#ifndef UI_OSC_HPP
#define UI_OSC_HPP

#include <SDL2/SDL.h>
#include <functional>
#include <string>

class UiOsc {
public:
    UiOsc();
    ~UiOsc();

    struct Config {
        float opacity = 0.7f;
        SDL_Color bg = {0, 0, 0, 200};
        SDL_Color text = {255, 255, 255, 255};
        int fontSize = 14;
    };

    void init(SDL_Renderer* ren, const Config& cfg);
    void init(SDL_Renderer* ren);
    void render();
    void setVisible(bool v) { m_visible = v; }
    bool isVisible() const { return m_visible; }

    void setStatus(const std::string& s) { m_status = s; }
    void setResult(const std::string& s) { m_result = s; }

    using KeyCallback = std::function<void(SDL_Event&)>;
    void setKeyCallback(KeyCallback cb) { m_key_cb = std::move(cb); }

private:
    SDL_Renderer* m_renderer{nullptr};
    Config m_cfg;
    bool m_visible{false};
    std::string m_status;
    std::string m_result;
    KeyCallback m_key_cb;
};

#endif