// Luna service client without the webOS SDK. The TV ships
// libluna-service2.so; we bind it with dlopen at runtime so the app
// builds on any host and still calls the real service on device.
#include "luna_bus.hpp"
#include <dlfcn.h>
#include <unistd.h>
#include <cstring>
#include <cstdio>

namespace {

struct LsApi {
    void* lib{nullptr};

    // Minimal opaque types matching the Luna ABI (pointers only, so
    // exact definitions are unnecessary).
    using LSHandleT = void;
    using LSMessageT = void;
    using LSMessageTokenT = unsigned long;

    using LSErrorInitFn = void (*)(void*);
    using LSErrorFreeFn = void (*)(void*);
    using LSCallFn = int (*)(LSHandleT*, const char*, const char*,
                             void* /*cb*/, void* /*ctx*/, LSMessageTokenT*, void* /*err*/);
    using LSRegisterFn = int (*)(const char*, LSHandleT**, void* /*err*/);
    using LSUnreserveFn = int (*)(LSHandleT*);
    using LSCloseFn = int (*)(LSHandleT*);
    using LSMessageGetPayloadFn = const char* (*)(LSMessageT*);

    LSErrorInitFn LSErrorInit{nullptr};
    LSErrorFreeFn LSErrorFree{nullptr};
    LSCallFn LSCall{nullptr};
    LSRegisterFn LSRegister{nullptr};
    LSUnreserveFn LSUnreserve{nullptr};
    LSCloseFn LSClose{nullptr};
    LSMessageGetPayloadFn LSMessageGetPayload{nullptr};

    // sizeof(LSError) on the TV. The struct holds message buffer + codes;
    // 512 bytes covers every webOS release we target and zero-init keeps
    // unknown tail fields safe.
    static constexpr size_t kErrorSize = 512;

    bool load() {
        if (lib) return true;
        for (const char* name : {"libluna-service2.so.3", "libluna-service2.so"}) {
            lib = dlopen(name, RTLD_NOW | RTLD_LOCAL);
            if (lib) break;
        }
        if (!lib) return false;
        if (!(LSErrorInit = (LSErrorInitFn)dlsym(lib, "LSErrorInit"))) return false;
        if (!(LSErrorFree = (LSErrorFreeFn)dlsym(lib, "LSErrorFree"))) return false;
        if (!(LSCall = (LSCallFn)dlsym(lib, "LSCall"))) return false;
        if (!(LSRegister = (LSRegisterFn)dlsym(lib, "LSRegister"))) return false;
        if (!(LSUnreserve = (LSUnreserveFn)dlsym(lib, "LSUnreserve"))) return false;
        if (!(LSClose = (LSCloseFn)dlsym(lib, "LSClose"))) return false;
        if (!(LSMessageGetPayload = (LSMessageGetPayloadFn)dlsym(lib, "LSMessageGetPayload"))) return false;
        return true;
    }

    void* make_error() {
        void* e = calloc(1, kErrorSize);
        if (LSErrorInit) LSErrorInit(e);
        return e;
    }

    // LSError layout we rely on: errcode near the start, message string after.
    // Fields verified against public Luna headers (palm/LSError.h).
    static int* error_code(void* e) { return (int*)((char*)e + 0); }
    static char* error_message(void* e) { return (char*)((char*)e + 8); }
};

LsApi& api() {
    static LsApi a;
    return a;
}

}  // namespace

LunaBus::LunaBus() = default;
LunaBus::~LunaBus() { shutdown(); }

bool LunaBus::init() {
    if (!api().load()) {
        fprintf(stderr, "libluna-service2 not available (not on TV?) - luna disabled\n");
        return false;
    }

    void* err = api().make_error();
    LsApi::LSHandleT* handle = nullptr;
    bool ok = api().LSRegister(nullptr, &handle, err) != 0;
    if (!ok) {
        fprintf(stderr, "LSRegister failed: %s\n", LsApi::error_message(err));
        api().LSErrorFree(err);
        free(err);
        return false;
    }
    api().LSErrorFree(err);
    free(err);

    m_handle = handle;
    return true;
}

void LunaBus::shutdown() {
    if (m_handle) {
        api().LSUnreserve(m_handle);
        api().LSClose(m_handle);
        m_handle = nullptr;
    }
}

bool LunaBus::call(const Message& msg) {
    if (!m_handle) return false;
    std::string uri = "luna://" + msg.service + "/" + msg.method;
    LsApi::LSMessageTokenT token = 0;

    // webOS firewalls / session managers intermittently answer with
    // "precondition not satisfied" (LS errcode 300) right after boot or
    // service restart. Retry with backoff before giving up.
    for (int attempt = 0; attempt < 3; ++attempt) {
        void* err = api().make_error();
        bool ok = api().LSCall((LsApi::LSHandleT*)m_handle, uri.c_str(), msg.payload.c_str(),
                               nullptr, nullptr, &token, err) != 0;
        if (ok) {
            api().LSErrorFree(err);
            free(err);
            return true;
        }
        fprintf(stderr, "Luna call failed (attempt %d): %s\n", attempt + 1, LsApi::error_message(err));
        int code = *LsApi::error_code(err);
        api().LSErrorFree(err);
        free(err);
        if (code != 300) return false;
        usleep(300000 * (attempt + 1));
    }
    return false;
}

bool LunaBus::subscribe(const Message& msg, std::function<void(const std::string&)> cb) {
    if (!m_handle) return false;
    std::string uri = "luna://" + msg.service + "/" + msg.method;
    LsApi::LSMessageTokenT token = 0;
    void* err = api().make_error();

    auto wrapper = [](void*, LsApi::LSMessageT* msg, void* cb_ptr) -> int {
        if (msg && cb_ptr) {
            const char* j = api().LSMessageGetPayload(msg);
            auto* func = static_cast<std::function<void(const std::string&)>*>(cb_ptr);
            (*func)(std::string(j));
            delete func;
        }
        return 0;
    };

    auto* cb_ptr = new std::function<void(const std::string&)>(std::move(cb));
    bool ok = api().LSCall((LsApi::LSHandleT*)m_handle, uri.c_str(), msg.payload.c_str(),
                           (void*)+wrapper, cb_ptr, &token, err) != 0;
    if (!ok) {
        fprintf(stderr, "Luna subscribe failed: %s\n", LsApi::error_message(err));
        api().LSErrorFree(err);
        free(err);
        delete cb_ptr;
        return false;
    }
    api().LSErrorFree(err);
    free(err);
    return true;
}
