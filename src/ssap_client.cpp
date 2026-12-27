#include "ssap_client.hpp"
#include <iostream>
#include <chrono>

using tcp = net::ip::tcp;

static std::atomic<uint64_t> s_req_id{0};

bool SSAPClient::connect(const std::string& host, unsigned port) {
    if (m_connected.load()) return true;

    // webOS TVs use self-signed certs; skip verification
    m_ssl_ctx.set_verify_mode(ssl::verify_none);

    try {
        tcp::resolver resolver(m_ioc);
        auto endpoints = resolver.resolve(host, std::to_string(port));

        beast::get_lowest_layer(m_stream).expires_after(std::chrono::seconds(5));
        net::connect(beast::get_lowest_layer(m_stream), endpoints);

        // SNI is required by some firmware builds
        if (!SSL_set_tlsext_host_name(m_stream.native_handle(), host.c_str())) {
            beast::error_code ec;
            throw beast::system_error(ec);
        }

        m_stream.handshake(ssl::stream_base::client);

        websocket::stream_base::timeout opt{};
        opt.handshake_timeout = std::chrono::seconds(5);
        m_stream.set_option(opt);

        // Port 3000 plain-WS is reset by firmware; 3001 TLS with Origin: file:// is accepted
        // (Beast generates Sec-WebSocket-Key itself; we only decorate the request)
        m_stream.handshake(host, "/",
            [](websocket::request_type& req) {
                req.set(net::http::field::origin, "file://");
            });

        m_connected.store(true);
        m_stop.store(false);
        m_thread = std::thread([this] { run(); });
        std::cout << "SSAP connected to " << host << ":" << port << "\n";
        return true;
    } catch (const std::exception& e) {
        std::cerr << "SSAP connect failed: " << e.what() << "\n";
        beast::error_code ec;
        beast::get_lowest_layer(m_stream).close(ec);
        m_connected.store(false);
        return false;
    }
}

void SSAPClient::disconnect() {
    m_stop.store(true);
    if (m_connected.load()) {
        try {
            beast::error_code ec;
            m_stream.close(websocket::close_code::normal, ec);
        } catch (...) {}
    }
    if (m_thread.joinable()) m_thread.join();
    m_connected.store(false);
}

bool SSAPClient::sendPayload(const std::string& payload) {
    if (!m_connected.load()) return false;
    std::lock_guard<std::mutex> lock(m_write_mutex);
    try {
        beast::error_code ec;
        m_stream.write(net::buffer(payload), ec);
        return !ec;
    } catch (const std::exception& e) {
        std::cerr << "SSAP send failed: " << e.what() << "\n";
        return false;
    }
}

void SSAPClient::send(const std::string& method, const json::object& params) {
    if (!m_connected.load()) return;

    json::object msg;
    msg["type"] = "request";
    msg["id"] = std::to_string(++s_req_id);
    msg["method"] = method;
    msg["params"] = params;

    sendPayload(json::serialize(msg));
}

void SSAPClient::registerService(const std::string& method) {
    json::object params;
    params["serviceName"] = "com.vince.vosk";
    params["method"] = method;
    send("register", params);
}

bool SSAPClient::handshake(const std::string& host, unsigned port) {
    // handshake happens in connect(); kept for interface parity
    return m_connected.load();
}

void SSAPClient::run() {
    while (!m_stop.load() && m_connected.load()) {
        try {
            beast::error_code ec;
            m_buffer.clear();
            m_stream.read(m_buffer, ec);
            if (ec) {
                if (!m_stop.load()) {
                    std::cerr << "SSAP read error: " << ec.message() << "\n";
                }
                m_connected.store(false);
                break;
            }
            std::string payload = beast::buffers_to_string(m_buffer.data());
            m_buffer.consume(m_buffer.size());
            dispatch(payload);
        } catch (const std::exception& e) {
            if (!m_stop.load()) std::cerr << "SSAP run error: " << e.what() << "\n";
            m_connected.store(false);
            break;
        }
    }
}

void SSAPClient::dispatch(const std::string& payload) {
    try {
        json::value v = json::parse(payload);
        const json::object& obj = v.as_object();

        // Track session id when the TV hands one back
        auto it = obj.find("sessionId");
        if (it != obj.end() && it->value().is_string()) {
            m_session_id = it->value().as_string().c_str();
        }

        // Respond to hello to keep the connection alive
        auto t = obj.find("type");
        if (t != obj.end() && t->value().as_string() == "hello") {
            json::object reply;
            reply["type"] = "hello";
            json::object config;
            config["manifest"] = json::object{
                {"manifestVersion", 1},
                {"signedManifestVersion", json::string()},
                {"appVersion", "1.0.0"},
                {"permissions", json::array()}
            };
            reply["config"] = config;
            sendPayload(json::serialize(reply));
        }

        if (m_msg_cb) m_msg_cb(v);
    } catch (const std::exception& e) {
        std::cerr << "SSAP dispatch error: " << e.what() << "\n";
    }
}
