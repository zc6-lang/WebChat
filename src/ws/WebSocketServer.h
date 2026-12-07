#pragma once

#include <muduo/net/TcpConnection.h>
#include <muduo/net/TcpServer.h>
#include <muduo/net/EventLoop.h>
#include <muduo/net/Buffer.h>
#include <muduo/net/TimerId.h>
#include <muduo/net/http/HttpRequest.h>
#include <string>
#include <functional>
#include <unordered_map>
#include <mutex>

namespace webchat {

// WebSocket 消息结构
struct WsMessage {
    enum Type { Text, Binary, Ping, Pong, Close };
    Type type;
    std::string payload;
};

// 每个 WebSocket 连接的会话数据
struct WsSession {
    muduo::net::TcpConnectionPtr conn;
    bool upgraded = false;
    std::string connId;        // 服务端生成的唯一连接 ID
    int userId = 0;            // 登录后设置
    std::string username;
    int64_t lastActiveMs = 0;  // 用于心跳保活
};

class WebSocketServer {
public:
    using OnConnect     = std::function<void(WsSession&)>;
    using OnMessage     = std::function<void(WsSession&, const WsMessage&)>;
    using OnDisconnect  = std::function<void(WsSession&)>;

    WebSocketServer(muduo::net::EventLoop* loop,
                    const muduo::net::InetAddress& listenAddr,
                    const std::string& name = "WebChatWs");

    void start();

    void setOnConnect(OnConnect cb)    { onConnect_ = std::move(cb); }
    void setOnMessage(OnMessage cb)    { onMessage_ = std::move(cb); }
    void setOnDisconnect(OnDisconnect cb) { onDisconnect_ = std::move(cb); }

    // 发送消息到指定连接
    void sendText(const WsSession& sess, const std::string& text);

    // 给指定用户的所有连接广播
    void sendToUser(int userId, const std::string& json);

    // 关闭连接
    void close(WsSession& sess);

    // 启动心跳定时检查
    void enableHeartbeat(int intervalSec, int timeoutSec);

    // 获取用户所有在线连接
    std::vector<WsSession> getUserSessions(int userId);

private:
    void onConnection(const muduo::net::TcpConnectionPtr& conn);
    void onMessage(const muduo::net::TcpConnectionPtr& conn,
                   muduo::net::Buffer* buf, muduo::Timestamp receiveTime);

    // 解析 WebSocket 帧
    void parseFrames(muduo::net::Buffer* buf, WsSession& sess);

    // 发送 WebSocket 帧（客户端必须有掩码，我们服务端发不带掩码）
    void writeFrame(const WsSession& sess, const WsMessage& msg);

    // 心跳检测
    void heartbeatCheck();

    muduo::net::TcpServer server_;
    muduo::net::EventLoop* loop_;

    OnConnect onConnect_;
    OnMessage onMessage_;
    OnDisconnect onDisconnect_;

    // connId -> WsSession
    std::mutex mu_;
    std::unordered_map<std::string, std::shared_ptr<WsSession>> sessions_;

    int heartbeatIntervalSec_ = 30;
    int heartbeatTimeoutSec_  = 90;
    muduo::net::TimerId heartbeatTimer_;
};

} // namespace webchat
