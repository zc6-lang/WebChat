#pragma once

#include <muduo/net/http/HttpServer.h>
#include <muduo/net/http/HttpRequest.h>
#include <muduo/net/http/HttpResponse.h>
#include <muduo/net/TcpServer.h>
#include <functional>
#include <string>
#include <map>
#include <regex>

namespace webchat {

// HTTP 路由框架：支持 method + path 正则 + handler
// 回调签名与 muduo HttpServer 一致：void(const HttpRequest&, HttpResponse*, ...)
using HttpHandler = std::function<void(const muduo::net::HttpRequest&,
                                       muduo::net::HttpResponse*,
                                       const std::smatch&)>;

// 简化版 JSON 响应工具
struct JsonResp {
    int code = 0;       // 0=成功, 非0=错误码
    std::string msg;
    std::string data;   // JSON 字符串

    std::string toJson() const;
};

class HttpServer {
public:
    HttpServer(muduo::net::EventLoop* loop,
               const muduo::net::InetAddress& listenAddr,
               const std::string& name = "WebChatHttp");

    void start();

    // 注册路由: pathRegex 是 std::regex 匹配
    void addRoute(const std::string& method,
                  const std::string& pathRegex,
                  HttpHandler handler);

    // 统一的请求处理（由 muduo 回调）
    void onRequest(const muduo::net::HttpRequest& req,
                   muduo::net::HttpResponse* resp);

private:
    struct Route {
        std::regex re;
        HttpHandler handler;
    };

    muduo::net::HttpServer server_;
    std::map<std::string, std::vector<Route>> routes_; // method -> routes
};

// 工具：从 HttpRequest 解析 JWT（Authorization: Bearer <token>）
std::string extractJwt(const muduo::net::HttpRequest& req);

// 工具：读取 body 为 string
std::string readBody(const muduo::net::HttpRequest& req);

// 工具：解析 query string / x-www-form-urlencoded
std::map<std::string, std::string> parseQuery(const std::string& qs);

} // namespace webchat
