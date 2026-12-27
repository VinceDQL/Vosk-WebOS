#ifndef LUNA_BUS_HPP
#define LUNA_BUS_HPP

#include <cstdint>
#include <functional>
#include <string>

struct LSHandle;

class LunaBus {
public:
    LunaBus();
    ~LunaBus();

    bool init();
    void shutdown();

    struct Message {
        std::string service;
        std::string method;
        std::string payload;
        std::string subscription_id;
    };

    bool call(const Message& msg);
    bool subscribe(const Message& msg, std::function<void(const std::string&)> callback);

    enum class Error {
        NONE = 0,
        CONNECTION_FAILED = 1,
        NO_PERMISSION = 300,
        SERVICE_NOT_FOUND = -1
    };

private:
    LSHandle* m_handle{nullptr};
    int m_subscribe_token{-1};
};

#endif