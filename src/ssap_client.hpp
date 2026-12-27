#ifndef SSAP_CLIENT_HPP
#define SSAP_CLIENT_HPP

#include <string>
#include <functional>
#include <atomic>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <boost/asio.hpp>
#include <boost/asio/ssl.hpp>
#include <boost/beast.hpp>
#include <boost/beast/ssl.hpp>
#include <boost/json.hpp>

namespace beast = boost::beast;
namespace websocket = beast::websocket;
namespace net = boost::asio;
namespace ssl = net::ssl;
namespace json = boost::json;

// SSAP WebSocket client for webOS TV (wss://TV:3001, Origin: file://).
// Responses are delivered on an internal thread via the message callback.
class SSAPClient {
public:
    SSAPClient() = default;
    ~SSAPClient() { disconnect(); }

    // host: TV IP. blocking until handshake completes (short timeout).
    bool connect(const std::string& host, unsigned port = 3001);
    void disconnect();

    bool isConnected() const { return m_connected.load(); }

    // Register a method for the TV to call us on (e.g. second-screen pairing).
    void registerService(const std::string& method);

    // Fire a request; response arrives via message callback.
    void send(const std::string& method, const json::object& params);

    using MessageCallback = std::function<void(const json::value&)>;
    void setMessageCallback(MessageCallback cb) { m_msg_cb = std::move(cb); }

    std::string getSessionId() const { return m_session_id; }
    void setSessionId(const std::string& id) { m_session_id = id; }

private:
    void run();                       // background thread: read loop
    bool handshake(const std::string& host, unsigned port);
    bool sendPayload(const std::string& payload);
    void dispatch(const std::string& payload);

    std::atomic<bool> m_connected{false};
    std::atomic<bool> m_stop{false};
    std::string m_session_id;

    net::io_context m_ioc;
    ssl::context m_ssl_ctx{ssl::context::tls_client};
    net::ssl::stream<net::ip::tcp::socket> m_stream{m_ioc, m_ssl_ctx};
    beast::flat_buffer m_buffer;
    std::mutex m_write_mutex;

    MessageCallback m_msg_cb;
    std::thread m_thread;
};

#endif
