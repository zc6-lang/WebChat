#pragma once

#include "http/HttpServer.h"
#include "ws/WebSocketServer.h"
#include <memory>

namespace webchat {

// 应用主控类，负责把所有模块串起来
class App {
public:
    static App& instance();

    // 初始化所有模块：Config -> MySQL -> Redis -> HTTP routes -> WS handlers
    bool init(const std::string& configPath);

    // 启动所有服务
    void start();

    // 等待信号优雅退出
    void wait();

    // 访问子模块
    HttpServer& http() { return *http_; }
    WebSocketServer& ws() { return *ws_; }
    muduo::net::EventLoop* loop() { return loop_; }

private:
    App() = default;

    muduo::net::EventLoop* loop_ = nullptr;
    std::unique_ptr<HttpServer> http_;
    std::unique_ptr<WebSocketServer> ws_;
};

} // namespace webchat
