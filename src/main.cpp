#include "App.h"

#include <muduo/base/Logging.h>
#include <muduo/net/EventLoop.h>

#include <csignal>
#include <iostream>

static void signalHandler(int sig) {
    LOG_INFO << "Received signal " << sig << ", shutting down...";
    // 简单退出（muduo EventLoop 会在下一次唤醒时停止）
    muduo::net::EventLoop::getEventLoopOfCurrentThread()->quit();
}

int main(int argc, char* argv[]) {
    // 日志
    muduo::Logger::setLogLevel(muduo::Logger::INFO);

    // 信号
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);

    std::string configPath = WEBCHAT_ROOT "/config/webchat.conf";
    if (argc > 1) configPath = argv[1];

    if (!webchat::App::instance().init(configPath)) {
        LOG_ERROR << "App init failed";
        return 1;
    }

    webchat::App::instance().start();
    webchat::App::instance().wait();

    LOG_INFO << "WebChat server exited normally.";
    return 0;
}
