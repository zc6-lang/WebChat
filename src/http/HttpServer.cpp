#include "http/HttpServer.h"
#include "util/Utils.h"
#include "common/Logger.h"

#include <muduo/net/http/HttpServer.h>
#include <muduo/net/http/HttpRequest.h>
#include <muduo/net/http/HttpResponse.h>
#include <sstream>

namespace webchat {

std::string JsonResp::toJson() const {
    std::ostringstream oss;
    oss << "{\"code\":" << code << ",\"msg\":\"" << utils::jsonEscape(msg)
        << "\",\"data\":" << (data.empty() ? "null" : data) << "}";
    return oss.str();
}

HttpServer::HttpServer(muduo::net::EventLoop* loop,
                       const muduo::net::InetAddress& listenAddr,
                       const std::string& name)
    : server_(loop, listenAddr, name) {
    server_.setHttpCallback([this](const muduo::net::HttpRequest& req,
                                    muduo::net::HttpResponse* resp) {
        this->onRequest(req, resp);
    });
}

void HttpServer::start() {
    server_.start();
}

void HttpServer::addRoute(const std::string& method,
                          const std::string& pathRegex,
                          HttpHandler handler) {
    Route r;
    r.re = std::regex(pathRegex);
    r.handler = std::move(handler);
    routes_[method].push_back(std::move(r));
}

void HttpServer::onRequest(const muduo::net::HttpRequest& req,
                            muduo::net::HttpResponse* resp) {
    std::string method = req.methodString();
    std::string path = req.path();

    auto it = routes_.find(method);
    if (it == routes_.end()) {
        // OPTIONS 预检
        resp->setStatusCode(muduo::net::HttpResponse::k200Ok);
        resp->setStatusMessage("OK");
        resp->addHeader("Access-Control-Allow-Origin", "*");
        resp->addHeader("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        resp->addHeader("Access-Control-Allow-Headers", "Authorization, Content-Type");
        if (method != "OPTIONS") {
            resp->setContentType("application/json");
            JsonResp r; r.code = 404; r.msg = "Not Found";
            resp->setBody(r.toJson());
        } else {
            resp->setCloseConnection(true);
        }
        return;
    }

    for (const auto& route : it->second) {
        std::smatch m;
        if (std::regex_match(path, m, route.re)) {
            try {
                resp->addHeader("Access-Control-Allow-Origin", "*");
                resp->addHeader("Access-Control-Allow-Headers", "Authorization, Content-Type");
                route.handler(req, resp, m);
            } catch (const std::exception& e) {
                WC_ERROR << "Handler exception: " << e.what();
                resp->setStatusCode(muduo::net::HttpResponse::k400BadRequest);
                resp->setContentType("application/json");
                JsonResp r; r.code = 500; r.msg = e.what();
                resp->setBody(r.toJson());
            }
            return;
        }
    }

    resp->setStatusCode(muduo::net::HttpResponse::k404NotFound);
    resp->setContentType("application/json");
    JsonResp r; r.code = 404; r.msg = "No matching route";
    resp->setBody(r.toJson());
}

std::string extractJwt(const muduo::net::HttpRequest& req) {
    std::string auth = req.getHeader("Authorization");
    if (auth.empty()) return "";
    const std::string prefix = "Bearer ";
    if (auth.rfind(prefix, 0) == 0) {
        return auth.substr(prefix.size());
    }
    return "";
}

std::string readBody(const muduo::net::HttpRequest& req) {
    // muduo HttpRequest 不包含 body，V1 约定 POST 数据通过 query string 传递
    // 优先从 query string 取（GET/POST 都可以用这种方式）
    const auto& q = req.query();
    return q;
}

std::map<std::string, std::string> parseQuery(const std::string& qs) {
    std::map<std::string, std::string> result;
    if (qs.empty()) return result;
    std::string s = qs;
    if (s[0] == '?') s.erase(0, 1);

    size_t pos = 0;
    while (pos < s.size()) {
        auto amp = s.find('&', pos);
        std::string seg = (amp == std::string::npos) ? s.substr(pos) : s.substr(pos, amp - pos);
        auto eq = seg.find('=');
        if (eq != std::string::npos) {
            std::string k = utils::urlDecode(seg.substr(0, eq));
            std::string v = utils::urlDecode(seg.substr(eq + 1));
            result[k] = v;
        }
        if (amp == std::string::npos) break;
        pos = amp + 1;
    }
    return result;
}

} // namespace webchat
