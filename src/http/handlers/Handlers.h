#pragma once

#include "http/HttpServer.h"

namespace webchat {

// Health check + root path
void registerHealthRoutes(HttpServer& http);

// 注册账号相关路由
void registerUserRoutes(HttpServer& http);

// 注册好友路由
void registerFriendRoutes(HttpServer& http);

// 注册消息相关（历史）
void registerMessageRoutes(HttpServer& http);

// 注册文件上传下载
void registerFileRoutes(HttpServer& http);

// 注册会话列表
void registerSessionRoutes(HttpServer& http);

} // namespace webchat
