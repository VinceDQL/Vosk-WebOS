#include "lg_voice_capture.hpp"
#include <SDL.h>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <algorithm>

VoiceCapture::VoiceCapture() = default;

VoiceCapture::~VoiceCapture() { shutdown(); }

bool VoiceCapture::init(int sample_rate) {
    m_rate = sample_rate;
    if (try_recordVoice()) return true;
    if (fallback_voiceinput_stream()) return true;
    return fallback_alsa_direct();
}

void VoiceCapture::shutdown() {
    if (m_pcm_handle) {
        snd_pcm_close(m_pcm_handle);
        m_pcm_handle = nullptr;
    }
}

bool VoiceCapture::try_recordVoice() {
    // Primary: voiceconductor/recordVoice.
    // Known broken: returns error 300 "precondition-not-satisfied" whenever LG's
    // own voice session is active. Revisit if a future firmware frees the mic.
    return false;
}

bool VoiceCapture::fallback_voiceinput_stream() {
    // Known broken: voiceinput/getDevices returns an empty device list on
    // current firmware, so there is no socket path to connect to.
    return false;
}

std::vector<std::string> VoiceCapture::enumerate_candidates() {
    // 1. Env override first (lets a user pin a device without a rebuild)
    std::vector<std::string> candidates;
    if (const char* env = getenv("VOXA_ALSA_DEVICE")) {
        candidates.push_back(env);
    }
    // 2. Known webOS TV capture nodes (MARS far-field DSP + USBMic)
    candidates.push_back("hw:0,10");   // MARS PCM (proven working on webOS 10.3.2 Lite)
    candidates.push_back("hw:0,13");   // MARS CAPTURE_TEST
    candidates.push_back("hw:1,0");    // MARS2 FARFIELD / USB mic
    candidates.push_back("default");   // ALSA plug proxy, last resort
    return candidates;
}

bool VoiceCapture::open_device(const std::string& dev) {
    snd_pcm_t* pcm = nullptr;
    int err = snd_pcm_open(&pcm, dev.c_str(), SND_PCM_STREAM_CAPTURE, 0);
    if (err < 0) return false;

    snd_pcm_hw_params_t* params;
    snd_pcm_hw_params_alloca(&params);
    snd_pcm_hw_params_any(pcm, params);

    if (snd_pcm_hw_params_set_access(pcm, params, SND_PCM_ACCESS_RW_INTERLEAVED) < 0 ||
        snd_pcm_hw_params_set_format(pcm, params, SND_PCM_FORMAT_S16_LE) < 0) {
        snd_pcm_close(pcm);
        return false;
    }

    unsigned rate = static_cast<unsigned>(m_rate);
    if (snd_pcm_hw_params_set_rate_near(pcm, params, &rate, 0) < 0 || rate != (unsigned)m_rate) {
        snd_pcm_close(pcm);
        return false;
    }

    if (snd_pcm_hw_params_set_channels(pcm, params, m_channels) < 0) {
        snd_pcm_close(pcm);
        return false;
    }

    // Generous periods so the DSP never overruns while we're busy rendering
    unsigned periods = 4;
    if (snd_pcm_hw_params_set_periods_near(pcm, params, &periods, 0) < 0) {
        snd_pcm_close(pcm);
        return false;
    }

    snd_pcm_uframes_t bufsz = m_buffer_frames * periods;
    snd_pcm_hw_params_set_buffer_size_near(pcm, params, &bufsz);

    if (snd_pcm_hw_params(pcm, params) < 0) {
        snd_pcm_close(pcm);
        return false;
    }

    m_pcm_handle = pcm;
    m_device = dev;
    fprintf(stderr, "VoiceCapture: using ALSA device %s @ %u Hz\n", dev.c_str(), rate);
    return true;
}

bool VoiceCapture::fallback_alsa_direct() {
    for (const auto& dev : enumerate_candidates()) {
        if (open_device(dev)) return true;
    }
    fprintf(stderr, "VoiceCapture: no ALSA capture device available\n");
    return false;
}

bool VoiceCapture::start() {
    if (!m_pcm_handle) return false;
    int err = snd_pcm_prepare(m_pcm_handle);
    if (err < 0) return false;
    return true;
}

bool VoiceCapture::stop() {
    shutdown();
    return true;
}

float* VoiceCapture::read(int* count) {
    if (count) *count = 0;
    if (!m_pcm_handle) return nullptr;

    std::vector<int16_t> raw(m_buffer_frames * m_channels);
    snd_pcm_sframes_t n = snd_pcm_readi(m_pcm_handle, raw.data(), m_buffer_frames);

    if (n < 0) {
        // Underrun/overrun: recover once, else reopen after a short backoff
        n = snd_pcm_recover(m_pcm_handle, n, 1);
        if (n < 0) {
            fprintf(stderr, "VoiceCapture: stream error, reopening %s\n", m_device.c_str());
            std::string dev = m_device;
            shutdown();
            SDL_Delay(100);
            if (!open_device(dev)) return nullptr;
            if (snd_pcm_prepare(m_pcm_handle) < 0) return nullptr;
            return nullptr;
        }
    }

    if (n <= 0) return nullptr;

    m_frame.resize(n * m_channels);
    for (snd_pcm_sframes_t i = 0; i < n * m_channels; ++i) {
        m_frame[i] = raw[i] / 32768.0f;
    }
    if (count) *count = static_cast<int>(n * m_channels);
    return m_frame.data();
}
