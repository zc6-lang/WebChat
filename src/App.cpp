#include "App.h"
#include "common/Config.h"
#include "cache/RedisClient.h"
#include "db/MySQLPool.h"
#include "util/JwtAuth.h"
#include "http/handlers/Handlers.h"
#include "service/MessageService.h"
#include "service/FileService.h"
#include "common/Logger.h"
#include "util/Utils.h"

#include <muduo/net/EventLoop.h>
#include <muduo/net/InetAddress.h>
#include <muduo/base/Logging.h>

#include <csignal>

namespace webchat {

App& App::instance() {
    static App inst;
    return inst;
}

bool App::init(const std::string& configPath) {
    WC_INFO << "========== WebChat V1.0 init ==========";

    // 1. 配置
    if (!CFG.load(configPath)) {
        WC_ERROR << "加载配置失败: " << configPath;
        return false;
    }
    WC_INFO << "Config loaded from " << configPath;

    // 2. JWT
    auth::JwtManager::instance().init(
        CFG.get("jwt.secret", "webchat-default-change-me-secret"),
        CFG.getInt("jwt.expire_sec", 7 * 86400));

    // 3. MySQL
    MySQLPool::Config mysqlCfg;
    mysqlCfg.host     = CFG.get("mysql.host", "127.0.0.1");
    mysqlCfg.port     = CFG.getInt("mysql.port", 3306);
    mysqlCfg.user     = CFG.get("mysql.user", "root");
    mysqlCfg.password = CFG.get("mysql.password", "");
    mysqlCfg.database = CFG.get("mysql.database", "webchat");
    mysqlCfg.maxConn  = CFG.getInt("mysql.max_conn", 16);
    if (!MySQLPool::instance().init(mysqlCfg)) {
        WC_ERROR << "MySQL 初始化失败";
        return false;
    }

    // 4. Redis
    RedisClient::Config redisCfg;
    redisCfg.host     = CFG.get("redis.host", "127.0.0.1");
    redisCfg.port     = CFG.getInt("redis.port", 6379);
    redisCfg.password = CFG.get("redis.password", "");
    redisCfg.db       = CFG.getInt("redis.db", 0);
    if (!RedisClient::instance().init(redisCfg)) {
        WC_ERROR << "Redis 初始化失败";
        return false;
    }

    // 5. EventLoop
    static muduo::net::EventLoop baseLoop;
    loop_ = &baseLoop;

    // 6. HTTP Server
    std::string httpIp   = CFG.get("http.ip", "0.0.0.0");
    int httpPort         = CFG.getInt("http.port", 8080);
    http_ = std::make_unique<HttpServer>(
        loop_, muduo::net::InetAddress(httpIp, httpPort));

    // 注册所有 HTTP 路由
    registerHealthRoutes(*http_);
    registerUserRoutes(*http_);
    registerFriendRoutes(*http_);
    registerMessageRoutes(*http_);
    registerFileRoutes(*http_);
    registerSessionRoutes(*http_);
    WC_INFO << "HTTP routes registered on " << httpIp << ":" << httpPort;

    // 7. WebSocket Server（可复用端口，但为简单 V1 独立端口）
    std::string wsIp   = CFG.get("ws.ip", "0.0.0.0");
    int wsPort         = CFG.getInt("ws.port", 8081);
    ws_ = std::make_unique<WebSocketServer>(
        loop_, muduo::net::InetAddress(wsIp, wsPort));

    // 设置 WS 回调
    ws_->setOnConnect([this](WsSession& sess) {
        WC_INFO << "WS connect connId=" << sess.connId;
        // 从 URL query 提取 token
        // 用户连接 /ws?token=xxx
        // 在 parse 的时候解析出来，存 session
        // 这里我们不自动绑定 userId，让客户端握手后发 AUTH 消息
    });

    ws_->setOnDisconnect([](WsSession& sess) {
        WC_INFO << "WS disconnect connId=" << sess.connId
                << " userId=" << sess.userId;
        // 下线
        if (sess.userId > 0) {
            RedisClient::instance().del(
                "online:" + std::to_string(sess.userId));
        }
    });

    ws_->setOnMessage([this](WsSession& sess, const WsMessage& msg) {
        if (msg.type != WsMessage::Text) return;
        // 消息格式：{"type":"auth|chat|ping|typing", ...}
        // 极简 json 解析
        std::string body = msg.payload;
        WC_INFO << "WS recv from userId=" << sess.userId << ": " << body;

        auto findStr = [&](const std::string& key) -> std::string {
            std::string q = "\"" + key + "\":";
            auto p = body.find(q);
            if (p == std::string::npos) return "";
            p += q.size();
            // skip whitespace
            while (p < body.size() && body[p] == ' ') ++p;
            if (p >= body.size()) return "";
            if (body[p] == '"') {
                ++p;
                auto end = body.find('"', p);
                if (end == std::string::npos) return "";
                return body.substr(p, end - p);
            } else {
                auto end = body.find_first_of(",}]", p);
                if (end == std::string::npos) end = body.size();
                return body.substr(p, end - p);
            }
        };

        std::string type = findStr("type");

        if (type == "auth") {
            std::string token = findStr("token");
            auth::UserClaim claim;
            std::string err;
            if (auth::JwtManager::instance().verify(token, &claim, &err)) {
                sess.userId = claim.userId;
                sess.username = claim.username;

                // Redis 在线
                RedisClient::instance().set(
                    "online:" + std::to_string(claim.userId),
                    sess.connId, CFG.getInt("ws.heartbeat_timeout_sec", 90));

                // 推送离线消息
                auto offlineMsgs = MessageService::instance().popOfflineMessages(claim.userId);
                if (!offlineMsgs.empty()) {
                    std::string offlineJson = "{\"type\":\"offline_msgs\",\"messages\":[";
                    for (size_t i = 0; i < offlineMsgs.size(); ++i) {
                        if (i > 0) offlineJson += ",";
                        offlineJson += offlineMsgs[i];
                    }
                    offlineJson += "]}";
                    ws_->sendText(sess, offlineJson);
                } else {
                    ws_->sendText(sess, "{\"type\":\"auth_ok\",\"user_id\":"
                        + std::to_string(claim.userId) + "}");
                }
                WC_INFO << "WS auth ok userId=" << claim.userId;
            } else {
                ws_->sendText(sess, "{\"type\":\"error\",\"msg\":\"token invalid\"}");
                ws_->close(sess);
            }
        } else if (type == "chat") {
            std::string toUserIdStr = findStr("to_user_id");
            std::string content = findStr("content");
            if (sess.userId == 0) {
                ws_->sendText(sess, "{\"type\":\"error\",\"msg\":\"unauthenticated\"}");
                return;
            }
            if (toUserIdStr.empty() || content.empty()) {
                ws_->sendText(sess, "{\"type\":\"error\",\"msg\":\"bad request\"}");
                return;
            }
            int toUserId = std::stoi(toUserIdStr);
            std::string err;
            int msgId = MessageService::instance().sendTextMessage(
                sess.userId, toUserId, content, &err);
            if (msgId == 0) {
                ws_->sendText(sess, "{\"type\":\"error\",\"msg\":\"" + utils::jsonEscape(err) + "\"}");
                return;
            }
            // 成功消息
            ChatMessage m;
            m.id = msgId; m.fromUserId = sess.userId; m.toUserId = toUserId;
            m.content = content; m.msgType = "text";
            m.createdAt = utils::nowSec();
            std::string jsonMsg = "{\"type\":\"chat\",\"message\":" + MessageService::toJson(m) + "}";
            // 推给对方
            if (RedisClient::instance().exists("online:" + std::to_string(toUserId))) {
                ws_->sendToUser(toUserId, jsonMsg);
            } else {
                MessageService::instance().cacheOfflineMessage(toUserId, jsonMsg);
            }
            // 回显自己
            ws_->sendText(sess, jsonMsg);
        } else if (type == "ping") {
            ws_->sendText(sess, "{\"type\":\"pong\"}");
        }
    });

    // 心跳
    int hbInterval = CFG.getInt("ws.heartbeat_interval_sec", 30);
    int hbTimeout  = CFG.getInt("ws.heartbeat_timeout_sec", 90);
    ws_->enableHeartbeat(hbInterval, hbTimeout);

    WC_INFO << "========== WebChat V1.0 init done ==========";
    return true;
}

void App::start() {
    http_->start();
    ws_->start();
    WC_INFO << "All services started.";
}

void App::wait() {
    loop_->loop();
}

} // namespace webchat
