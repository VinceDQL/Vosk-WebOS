#ifndef VOSK_RECOGNIZER_HPP
#define VOSK_RECOGNIZER_HPP

#include <string>
#include <vector>

// Forward declare opaque types from vosk_api.h (C header)
extern "C" {
struct VoskModel;
struct VoskRecognizer;
}

class VoskRecognizer {
public:
    VoskRecognizer();
    ~VoskRecognizer();

    bool init(const std::string& model_path);
    void shutdown();

    void process_frame(const float* samples, int count);
    const char* getLatestText() const { return m_latest_text.c_str(); }
    bool isReady() const { return m_ready; }

    struct Intent {
        std::string type;
        std::string query;
        std::string app_id;
    };

    std::vector<Intent> parseIntent(const std::string& text);

private:
    VoskModel* m_rec_model{nullptr};
    VoskRecognizer* m_recognizer{nullptr};
    bool m_ready{false};
    int m_sample_rate{16000};
    std::string m_latest_text;
};

#endif