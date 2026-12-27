#ifndef LG_VOICE_CAPTURE_HPP
#define LG_VOICE_CAPTURE_HPP

#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include <alsa/asoundlib.h>

class VoiceCapture {
public:
    VoiceCapture();
    ~VoiceCapture();

    bool init(int sample_rate = 16000);
    void shutdown();

    // Returns a pointer to `count` float samples (interleaved), or nullptr if no data.
    // The pointer stays valid until the next read() call.
    float* read(int* count = nullptr);
    bool start();
    bool stop();

    bool isReady() const { return m_pcm_handle != nullptr; }
    const std::string& deviceName() const { return m_device; }

private:
    snd_pcm_t* m_pcm_handle{nullptr};
    int m_rate{16000};
    int m_channels{1};
    int m_buffer_frames{512};
    std::vector<float> m_frame;   // latest converted frame
    std::string m_device;

    bool try_recordVoice();
    bool fallback_voiceinput_stream();
    bool fallback_alsa_direct();
    bool open_device(const std::string& dev);   // open+configure one ALSA device
    static std::vector<std::string> enumerate_candidates();
};

#endif
