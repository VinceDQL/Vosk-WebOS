#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <string>
#include "luna_bus.hpp"
#include "lg_voice_capture.hpp"
#include "vosk_recognizer.hpp"
#include "ssap_client.hpp"
#include "ui_osc.hpp"

static volatile bool running = true;

void setup_signal_handlers() {
    signal(SIGINT, [](int) { running = false; });
    signal(SIGTERM, [](int) { running = false; });
}

// The mic button only reaches us if org.webosbrew.inputhook is installed and
// remaps it. Probe for it so we can tell the user what to expect instead of
// silently never waking. Voice capture itself works regardless (ALSA path).
static bool probe_input_hook() {
    // Homebrew Channel installs inputhook under the developer apps dir
    const char* paths[] = {
        "/media/developer/apps/usr/palm/services/org.webosbrew.inputhook",
        "/media/cryptofs/apps/usr/palm/services/org.webosbrew.inputhook",
    };
    for (const char* p : paths) {
        if (access(p, F_OK) == 0) return true;
    }
    return false;
}

int main(int argc, char* argv[]) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS) != 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window* win = SDL_CreateWindow("Vosk",
        SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
        800, 480,
        SDL_WINDOW_BORDERLESS | SDL_WINDOW_ALWAYS_ON_TOP);
    if (!win) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);
    if (!ren) {
        fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }

    // Initialize subsystems
    LunaBus luna;
    if (!luna.init()) {
        fprintf(stderr, "Luna bus init failed\n");
    }

    SSAPClient ssap;
    {
        // TV address: from SSAP_TV env, else the device we provisioned (192.168.0.115)
        const char* tv_ip = getenv("SSAP_TV");
        std::string host = tv_ip ? tv_ip : "192.168.0.115";
        if (!ssap.connect(host)) {
            fprintf(stderr, "SSAP connect failed to %s (continuing without TV control)\n", host.c_str());
        }
    }

    VoiceCapture capture;
    if (!capture.init(16000)) {
        fprintf(stderr, "Voice capture init failed\n");
    }

    VoskRecognizer recognizer;
    // Model may land in different places depending on how the app was
    // installed / launched; search known candidates instead of hardcoding one.
    std::string model_path;
    if (argc > 1) {
        model_path = argv[1];
    } else if (const char* env = getenv("VOXA_MODEL")) {
        model_path = env;
    } else {
        for (const char* cand : {
                 "/media/internal/.voxa/model",
                 "/media/developer/.voxa/model",
                 "/home/root/.voxa/model",
                 "/opt/vosk/model",
             }) {
            std::string probe = std::string(cand) + "/conf";
            FILE* f = fopen(probe.c_str(), "r");
            if (f) { fclose(f); model_path = cand; break; }
            // Vosk small models ship conf/ but be lenient: accept final.mdl too
            probe = std::string(cand) + "/final.mdl";
            f = fopen(probe.c_str(), "r");
            if (f) { fclose(f); model_path = cand; break; }
        }
        if (model_path.empty()) model_path = "/media/internal/.voxa/model";
    }
    if (!recognizer.init(model_path.c_str())) {
        fprintf(stderr, "Vosk recognizer init failed at %s\n", model_path.c_str());
    }

    // Initialize orbit overlay UI
    UiOsc ui;
    UiOsc::Config ui_cfg;
    ui_cfg.fontSize = 18;
    ui.init(ren, ui_cfg);
    ui.setVisible(true);

    if (probe_input_hook()) {
        ui.setStatus("mic button ready");
    } else {
        // No input hook: mic key won't reach us. The app still listens on the
        // far-field mic continuously, so speech works without the button.
        ui.setStatus("inputhook missing - voice still on");
        fprintf(stderr,
            "org.webosbrew.inputhook not found; mic button won't trigger this app.\n"
            "Continuous far-field capture is active, so just speak instead.\n");
    }

    // Start audio capture
    capture.start();

    setup_signal_handlers();

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = false;
        }

        // Process audio if available (ALSA fallback)
        int n = 0;
        float* audio = capture.read(&n);
        if (audio && n > 0 && recognizer.isReady()) {
            recognizer.process_frame(audio, n);
            ui.setResult(recognizer.getLatestText());
        }

        // Render orbit overlay
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 200);
        SDL_Rect overlay_rect{20, 20, 400, 120};
        SDL_RenderFillRect(ren, &overlay_rect);
        SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
        ui.render();

        SDL_RenderPresent(ren);
        SDL_Delay(16);
    }

    capture.stop();
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}