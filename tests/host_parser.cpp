#include <string>
#include <sstream>
#include <cassert>
#include <iostream>

// Simple host parser for WS/WSS URLs
struct HostInfo {
    std::string scheme;
    std::string host;
    uint16_t port;
    std::string origin;
};

HostInfo parseWsUrl(const std::string& url) {
    HostInfo result;
    size_t scheme_end = url.find("://");
    if (scheme_end == std::string::npos) return result;

    result.scheme = url.substr(0, scheme_end);
    std::string rest = url.substr(scheme_end + 3);

    // Check for path after host:port
    size_t path_start = rest.find('/');
    std::string host_port = (path_start != std::string::npos) ? rest.substr(0, path_start) : rest;

    size_t colon_pos = host_port.find(':');
    if (colon_pos != std::string::npos) {
        result.host = host_port.substr(0, colon_pos);
        result.port = static_cast<uint16_t>(std::stoi(host_port.substr(colon_pos + 1)));
    } else {
        result.host = host_port;
        result.port = (result.scheme == "wss") ? 443 : 80;
    }

    result.origin = "file://" + result.host;
    return result;
}

int main() {
    // Test case 1: Standard WSS URL
    {
        auto info = parseWsUrl("wss://192.168.0.115:3001");
        assert(info.scheme == "wss");
        assert(info.host == "192.168.0.115");
        assert(info.port == 3001);
        assert(info.origin == "file://192.168.0.115");
        std::cout << "Test 1 passed: wss://192.168.0.115:3001\n";
    }

    // Test case 2: WS URL
    {
        auto info = parseWsUrl("ws://192.168.0.115:3000");
        assert(info.scheme == "ws");
        assert(info.host == "192.168.0.115");
        assert(info.port == 3000);
        std::cout << "Test 2 passed: ws://192.168.0.115:3000\n";
    }

    // Test case 3: Host with path
    {
        auto info = parseWsUrl("wss://127.0.0.1:3001/api");
        assert(info.host == "127.0.0.1");
        assert(info.port == 3001);
        std::cout << "Test 3 passed: wss://127.0.0.1:3001/api\n";
    }

    std::cout << "All tests passed!\n";
    return 0;
}