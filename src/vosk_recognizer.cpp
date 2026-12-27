#include "vosk_recognizer.hpp"
#include <vosk_api.h>
#include <cstring>
#include <cstdio>
#include <algorithm>
#include <cmath>

VoskRecognizer::VoskRecognizer() = default;
VoskRecognizer::~VoskRecognizer() { shutdown(); }

bool VoskRecognizer::init(const std::string& model_path) {
    m_rec_model = vosk_model_new(model_path.c_str());
    if (!m_rec_model) {
        fprintf(stderr, "Failed to load Vosk model from %s\n", model_path.c_str());
        return false;
    }

    m_recognizer = vosk_recognizer_new(m_rec_model, m_sample_rate);
    if (!m_recognizer) {
        fprintf(stderr, "Failed to create Vosk recognizer\n");
        vosk_model_free(m_rec_model);
        m_rec_model = nullptr;
        return false;
    }

    m_ready = true;
    return true;
}

void VoskRecognizer::shutdown() {
    if (m_recognizer) {
        vosk_recognizer_free(m_recognizer);
        m_recognizer = nullptr;
    }
    if (m_rec_model) {
        vosk_model_free(m_rec_model);
        m_rec_model = nullptr;
    }
    m_ready = false;
}

void VoskRecognizer::process_frame(const float* samples, int count) {
    if (!m_ready) return;

    // Convert float[-1,1] to s16LE
    std::vector<int16_t> buf(count);
    for (int i = 0; i < count; ++i) {
        float v = samples[i];
        v = std::max(-1.0f, std::min(1.0f, v));
        buf[i] = static_cast<int16_t>(v * 32767.0f);
    }

    if (vosk_recognizer_accept_waveform_s(m_recognizer,
                                          reinterpret_cast<const char*>(buf.data()),
                                          count * 2)) {
        const char* text = vosk_recognizer_result(m_recognizer);
        m_latest_text = text ? text : "";
    }
}

std::vector<VoskRecognizer::Intent> VoskRecognizer::parseIntent(const std::string& text) {
    std::vector<Intent> intents;

    // Very simple fuzzy matching - expand with production rules
    std::string lower = text;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);

    if (lower.find("youtube") != std::string::npos || lower.find("yt") != std::string::npos) {
        intents.push_back({"youtube_search", "", "com.webos.app.youtube"});
    }
    if (lower.find("spotify") != std::string::npos) {
        intents.push_back({"spotify_search", "", "com.spotify.mobile.android"});
    }
    if (lower.find("stremio") != std::string::npos) {
        intents.push_back({"stremio_search", "", "com.stremio.stremio"});
    }

    return intents;
}