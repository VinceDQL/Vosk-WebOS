#include "luna_bus.hpp"
#include <SDL.h>
#include <luna-service/LunaService.h>
#include <cstring>
#include <cstdio>

LunaBus::LunaBus() = default;
LunaBus::~LunaBus() { shutdown(); }

bool LunaBus::init() {
    LSError ls_err;
    LSErrorInit(&ls_err);
    LSHandle* handle = nullptr;
    bool ok = LSRegister(nullptr, &handle, &ls_err);
    if (!ok) {
        fprintf(stderr, "LSRegister failed: %s\n", ls_err.message);
        LSErrorFree(&ls_err);
        return false;
    }
    m_handle = handle;
    return true;
}

void LunaBus::shutdown() {
    if (m_handle) {
        LSError ls_err;
        LSErrorInit(&ls_err);
        LSUnreserve(m_handle);
        LSClose(m_handle);
        m_handle = nullptr;
    }
}

bool LunaBus::call(const Message& msg) {
    std::string uri = "luna://" + msg.service + "/" + msg.method;
    LSMessageToken token;

    // webOS firewalls / session managers intermittently answer with
    // "precondition not satisfied" (LS errcode 300) right after boot or
    // service restart. Retry with backoff before giving up.
    for (int attempt = 0; attempt < 3; ++attempt) {
        LSError ls_err;
        LSErrorInit(&ls_err);

        bool ok = LSCall(m_handle, uri.c_str(), msg.payload.c_str(),
                         nullptr, nullptr, &token, &ls_err);
        if (ok) return true;

        fprintf(stderr, "Luna call failed (attempt %d): %s\n", attempt + 1, ls_err.message);
        bool retry = ls_err.error_code == 300;  // precondition-not-satisfied
        LSErrorFree(&ls_err);
        if (!retry) return false;

        SDL_Delay(300 * (attempt + 1));
    }
    return false;
}

bool LunaBus::subscribe(const Message& msg, std::function<void(const std::string&)> cb) {
    std::string uri = "luna://" + msg.service + "/" + msg.method;
    LSMessageToken token;
    LSError ls_err;
    LSErrorInit(&ls_err);

    auto wrapper = [](LSHandle*, LSMessage* msg, void* cb_ptr) -> int {
        if (msg && cb_ptr) {
            const char* j = LSMessageGetPayload(msg);
            auto* func = static_cast<std::function<void(const std::string&)>*>(cb_ptr);
            (*func)(std::string(j));
            delete func;  // Clean up after calling
        }
        return 0;
    };

    auto* cb_ptr = new std::function<void(const std::string&)>(std::move(cb));
    bool ok = LSCall(m_handle, uri.c_str(), msg.payload.c_str(),
                     wrapper, cb_ptr, &token, &ls_err);
    if (!ok) {
        fprintf(stderr, "Luna subscribe failed: %s\n", ls_err.message);
        LSErrorFree(&ls_err);
        delete cb_ptr;  // Free the callback on failure
        return false;
    }
    return true;
}