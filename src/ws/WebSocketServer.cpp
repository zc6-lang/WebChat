#include "ws/WebSocketServer.h"
#include "common/Logger.h"
#include "util/Utils.h"
#include "http/HttpServer.h"   // for parseQuery

#include <muduo/net/TcpConnection.h>
#include <muduo/net/TcpServer.h>
#include <muduo/net/EventLoop.h>
#include <muduo/net/Buffer.h>
#include <muduo/net/http/HttpContext.h>
#include <muduo/net/http/HttpRequest.h>

#include <openssl/evp.h>
#include <algorithm>
#include <cstring>
#include <vector>
#include <boost/any.hpp>

namespace webchat {

WebSocketServer::WebSocketServer(muduo::net::EventLoop* loop,
                                 const muduo::net::InetAddress& listenAddr,
                                 const std::string& name)
    : server_(loop, listenAddr, name), loop_(loop) {
    server_.setConnectionCallback([this](const muduo::net::TcpConnectionPtr& conn) {
        this->onConnection(conn);
    });
    server_.setMessageCallback([this](const muduo::net::TcpConnectionPtr& conn,
                                       muduo::net::Buffer* buf,
                                       muduo::Timestamp t) {
        this->onMessage(conn, buf, t);
    });
}

void WebSocketServer::start() {
    server_.start();
    WC_INFO << "WebSocketServer started on " << server_.ipPort();
}

void WebSocketServer::enableHeartbeat(int intervalSec, int timeoutSec) {
    heartbeatIntervalSec_ = intervalSec;
    heartbeatTimeoutSec_ = timeoutSec;
    loop_->runEvery(intervalSec, [this] { this->heartbeatCheck(); });
}

static std::shared_ptr<WsSession> getSession(const muduo::net::TcpConnectionPtr& conn) {
    try {
        return boost::any_cast<std::shared_ptr<WsSession>>(conn->getContext());
    } catch (...) {
        return nullptr;
    }
}

void WebSocketServer::onConnection(const muduo::net::TcpConnectionPtr& conn) {
    if (conn->connected()) {
        auto sess = std::make_shared<WsSession>();
        sess->conn = conn;
        sess->connId = utils::randomHex(16);
        sess->lastActiveMs = utils::nowMs();
        {
            std::lock_guard<std::mutex> lock(mu_);
            sessions_[sess->connId] = sess;
        }
        conn->setContext(sess);
    } else {
        auto sess = getSession(conn);
        if (sess) {
            auto sid = sess->connId;
            bool shouldCb = sess->upgraded;
            int uid = sess->userId;
            {
                std::lock_guard<std::mutex> lock(mu_);
                sessions_.erase(sid);
            }
            if (shouldCb && onDisconnect_) {
                (*sess).userId = uid;
                onDisconnect_(*sess);
            }
        }
    }
}

void WebSocketServer::onMessage(const muduo::net::TcpConnectionPtr& conn,
                                 muduo::net::Buffer* buf, muduo::Timestamp receiveTime) {
    auto sess = getSession(conn);
    if (!sess) return;

    if (!sess->upgraded) {
        // 解析 HTTP 握手请求
        muduo::net::HttpContext ctx;
        while (buf->readableBytes() > 0) {
            bool ok = ctx.parseRequest(buf, receiveTime);
            if (!ok) {
                WC_WARN << "HTTP parse error";
                conn->shutdown();
                return;
            }
            if (ctx.gotAll()) {
                break;
            }
        }

        if (!ctx.gotAll()) return;

        const auto& req = ctx.request();
        std::string upgrade = req.getHeader("Upgrade");
        std::transform(upgrade.begin(), upgrade.end(), upgrade.begin(), ::tolower);
        if (upgrade != "websocket") {
            conn->send("HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\n\r\n");
            conn->shutdown();
            return;
        }

        std::string key = req.getHeader("Sec-WebSocket-Key");
        if (key.empty()) {
            conn->shutdown();
            return;
        }
        // SHA1
        std::string acceptKey = key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
        unsigned char md[20];
        EVP_MD_CTX* mdctx = EVP_MD_CTX_new();
        EVP_DigestInit_ex(mdctx, EVP_sha1(), nullptr);
        EVP_DigestUpdate(mdctx, acceptKey.data(), acceptKey.size());
        unsigned int mdlen = 0;
        EVP_DigestFinal_ex(mdctx, md, &mdlen);
        EVP_MD_CTX_free(mdctx);
        // base64
        static const char b64[] =
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string b64out;
        for (int i = 0; i < 20; i += 3) {
            uint32_t triple = (uint32_t(md[i]) << 16) |
                              (i + 1 < 20 ? uint32_t(md[i+1]) << 8 : 0) |
                              (i + 2 < 20 ? uint32_t(md[i+2]) : 0);
            b64out.push_back(b64[(triple >> 18) & 0x3f]);
            b64out.push_back(b64[(triple >> 12) & 0x3f]);
            b64out.push_back(i + 1 < 20 ? b64[(triple >> 6) & 0x3f] : '=');
            b64out.push_back(i + 2 < 20 ? b64[triple & 0x3f] : '=');
        }

        conn->send("HTTP/1.1 101 Switching Protocols\r\n"
                   "Upgrade: websocket\r\n"
                   "Connection: Upgrade\r\n"
                   "Sec-WebSocket-Accept: " + b64out + "\r\n\r\n");
        sess->upgraded = true;
        sess->lastActiveMs = utils::nowMs();

        if (onConnect_) onConnect_(*sess);
        return;
    }

    // 已升级，按 WebSocket 帧解析
    sess->lastActiveMs = utils::nowMs();
    parseFrames(buf, *sess);
}

void WebSocketServer::parseFrames(muduo::net::Buffer* buf, WsSession& sess) {
    while (buf->readableBytes() >= 2) {
        const char* data = buf->peek();
        unsigned char byte0 = (unsigned char)data[0];
        unsigned char byte1 = (unsigned char)data[1];

        int opcode = byte0 & 0x0f;
        bool masked = byte1 & 0x80;
        uint64_t payloadLen = byte1 & 0x7f;
        size_t headerLen = 2;

        if (payloadLen == 126) {
            if (buf->readableBytes() < 4) return;
            payloadLen = (uint8_t)data[2] << 8 | (uint8_t)data[3];
            headerLen = 4;
        } else if (payloadLen == 127) {
            if (buf->readableBytes() < 10) return;
            payloadLen = 0;
            for (int i = 0; i < 8; ++i) {
                payloadLen = (payloadLen << 8) | (uint8_t)data[2 + i];
            }
            headerLen = 10;
        }

        uint8_t mask[4] = {0};
        if (masked) {
            if (buf->readableBytes() < headerLen + 4) return;
            memcpy(mask, data + headerLen, 4);
            headerLen += 4;
        }

        if (buf->readableBytes() < headerLen + payloadLen) return;

        std::string payload(payloadLen, '\0');
        if (payloadLen > 0) {
            memcpy(&payload[0], data + headerLen, payloadLen);
            if (masked) {
                for (uint64_t i = 0; i < payloadLen; ++i) {
                    payload[i] ^= mask[i % 4];
                }
            }
        }

        buf->retrieve(headerLen + payloadLen);

        WsMessage msg;
        switch (opcode) {
            case 0x1: msg.type = WsMessage::Text;   break;
            case 0x2: msg.type = WsMessage::Binary; break;
            case 0x9: {
                WsMessage pong; pong.type = WsMessage::Pong; pong.payload = payload;
                writeFrame(sess, pong);
                continue;
            }
            case 0xA: continue;
            case 0x8:
                writeFrame(sess, WsMessage{WsMessage::Close, ""});
                close(sess);
                return;
            default:  continue;
        }
        msg.payload = std::move(payload);

        if (onMessage_) onMessage_(sess, msg);
    }
}

void WebSocketServer::writeFrame(const WsSession& sess, const WsMessage& msg) {
    std::string frame;
    unsigned char byte0 = 0x80;
    switch (msg.type) {
        case WsMessage::Text:   byte0 |= 0x1; break;
        case WsMessage::Binary: byte0 |= 0x2; break;
        case WsMessage::Ping:   byte0 |= 0x9; break;
        case WsMessage::Pong:   byte0 |= 0xA; break;
        case WsMessage::Close:  byte0 |= 0x8; break;
    }
    frame.push_back((char)byte0);

    uint64_t len = msg.payload.size();
    if (len < 126) {
        frame.push_back((char)len);
    } else if (len < 65536) {
        frame.push_back((char)126);
        frame.push_back((char)((len >> 8) & 0xff));
        frame.push_back((char)(len & 0xff));
    } else {
        frame.push_back((char)127);
        for (int i = 7; i >= 0; --i) {
            frame.push_back((char)((len >> (i * 8)) & 0xff));
        }
    }
    frame += msg.payload;
    sess.conn->send(frame);
}

void WebSocketServer::sendText(const WsSession& sess, const std::string& text) {
    WsMessage m; m.type = WsMessage::Text; m.payload = text;
    writeFrame(sess, m);
}

void WebSocketServer::sendToUser(int userId, const std::string& json) {
    std::vector<std::shared_ptr<WsSession>> targets;
    {
        std::lock_guard<std::mutex> lock(mu_);
        for (auto& [id, sess] : sessions_) {
            if (sess->userId == userId && sess->upgraded) {
                targets.push_back(sess);
            }
        }
    }
    for (auto& s : targets) {
        WsMessage m; m.type = WsMessage::Text; m.payload = json;
        writeFrame(*s, m);
    }
}

void WebSocketServer::close(WsSession& sess) {
    sess.conn->shutdown();
}

std::vector<WsSession> WebSocketServer::getUserSessions(int userId) {
    std::vector<WsSession> out;
    std::lock_guard<std::mutex> lock(mu_);
    for (auto& [id, sess] : sessions_) {
        if (sess->userId == userId && sess->upgraded) out.push_back(*sess);
    }
    return out;
}

void WebSocketServer::heartbeatCheck() {
    int64_t now = utils::nowMs();
    std::vector<std::shared_ptr<WsSession>> dead;
    {
        std::lock_guard<std::mutex> lock(mu_);
        for (auto& [id, sess] : sessions_) {
            if (!sess->upgraded) continue;
            if (now - sess->lastActiveMs > heartbeatTimeoutSec_ * 1000) {
                dead.push_back(sess);
            }
        }
    }
    for (auto& d : dead) {
        WC_INFO << "heartbeat: close conn " << d->connId
                << " userId=" << d->userId;
        d->conn->shutdown();
    }
}

} // namespace webchat
