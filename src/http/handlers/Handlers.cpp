#include "http/handlers/Handlers.h"
#include "http/HttpServer.h"
#include "http/ResponseHelper.h"
#include "service/UserService.h"
#include "service/FriendService.h"
#include "service/MessageService.h"
#include "service/FileService.h"
#include "service/SessionService.h"
#include "util/JwtAuth.h"
#include "util/Utils.h"
#include "common/Logger.h"

#include <muduo/net/http/HttpRequest.h>
#include <muduo/net/http/HttpResponse.h>

#include <fstream>
#include <sstream>
#include <regex>

namespace webchat {

// ============ 公共辅助 ============
namespace {
// JWT verify 成功后必须再查 DB 确认用户仍存在。
// 防止 /tmp datadir 被清后，旧 token 仍能通过 JWT 签名校验但 userId 在 DB 中已不存在。
bool isUserAlive(int userId) {
    User u;
    return UserService::instance().getById(userId, &u);
}
} // anon

// ============ Health Check ============
void registerHealthRoutes(HttpServer& http) {
    http.addRoute("GET", "^/api/health/?$",
        [](const muduo::net::HttpRequest& req,
           muduo::net::HttpResponse* resp, const std::smatch&) {
        HttpResponseHelper::json(resp, 200, 0, "ok", "{\"service\":\"webchat\",\"version\":\"1.0\"}");
    });
    http.addRoute("GET", "^/?$",
        [](const muduo::net::HttpRequest& req,
           muduo::net::HttpResponse* resp, const std::smatch&) {
        HttpResponseHelper::json(resp, 200, 0, "ok", "{\"service\":\"webchat\",\"version\":\"1.0\"}");
    });
}

// ============ 账号路由 ============
void registerUserRoutes(HttpServer& http) {
    // POST /api/user/register
    http.addRoute("POST", "^/api/user/register/?$",
        [](const muduo::net::HttpRequest& req,
           muduo::net::HttpResponse* resp, const std::smatch&) {
        auto qs = parseQuery(readBody(req));
        std::string username = qs["username"];
        std::string password = qs["password"];
        std::string nickname = qs["nickname"];
        int userId = 0;
        std::string err;
        if (!UserService::instance().registerUser(username, password, nickname, &userId, &err)) {
            HttpResponseHelper::json(resp, 200, 400, err);
            return;
        }
        std::string token = auth::JwtManager::instance().sign(userId, username);
        std::ostringstream oss;
        oss << "{\"user_id\":" << userId << ",\"token\":\""
            << utils::jsonEscape(token) << "\"}";
        HttpResponseHelper::json(resp, 200, 0, "ok", oss.str());
    });

    // POST /api/user/login
    http.addRoute("POST", "^/api/user/login/?$",
        [](const muduo::net::HttpRequest& req,
           muduo::net::HttpResponse* resp, const std::smatch&) {
        auto qs = parseQuery(readBody(req));
        std::string username = qs["username"];
        std::string password = qs["password"];
        int userId = 0;
        std::string err;
        if (!UserService::instance().login(username, password, &userId, &err)) {
            HttpResponseHelper::json(resp, 200, 401, err);
            return;
        }
        std::string token = auth::JwtManager::instance().sign(userId, username);
        User u;
        UserService::instance().getById(userId, &u);
        std::ostringstream oss;
        oss << "{\"token\":\"" << utils::jsonEscape(token)
            << "\",\"user\":" << UserService::toJson(u) << "}";
        HttpResponseHelper::json(resp, 200, 0, "ok", oss.str());
    });

    // GET /api/user/me
    http.addRoute("GET", "^/api/user/me/?$",
        [](const muduo::net::HttpRequest& req,
           muduo::net::HttpResponse* resp, const std::smatch&) {
        std::string token = extractJwt(req);
        auth::UserClaim claim;
        std::string err;
        if (!auth::JwtManager::instance().verify(token, &claim, &err)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        User u;
        if (!UserService::instance().getById(claim.userId, &u)) {
            HttpResponseHelper::json(resp, 200, 404, "用户不存在");
            return;
        }
        HttpResponseHelper::json(resp, 200, 0, "ok", UserService::toJson(u));
    });

    // PUT /api/user/profile
    http.addRoute("PUT", "^/api/user/profile/?$",
        [](const muduo::net::HttpRequest& req,
           muduo::net::HttpResponse* resp, const std::smatch&) {
        std::string token = extractJwt(req);
        auth::UserClaim claim;
        if (!auth::JwtManager::instance().verify(token, &claim)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        if (!isUserAlive(claim.userId)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        auto qs = parseQuery(readBody(req));
        UserService::instance().updateProfile(claim.userId,
            qs["nickname"], qs["avatar"], qs["signature"]);
        HttpResponseHelper::json(resp, 200, 0, "ok");
    });

    // GET /api/user/search?keyword=xxx
    http.addRoute("GET", "^/api/user/search/?$",
        [](const muduo::net::HttpRequest& req,
           muduo::net::HttpResponse* resp, const std::smatch&) {
        std::string token = extractJwt(req);
        auth::UserClaim claim;
        if (!auth::JwtManager::instance().verify(token, &claim)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        if (!isUserAlive(claim.userId)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        auto query = parseQuery(req.query());
        auto users = UserService::instance().searchByUsername(
            query["keyword"], 20);
        std::ostringstream oss;
        oss << "[";
        for (size_t i = 0; i < users.size(); ++i) {
            if (i > 0) oss << ",";
            oss << UserService::toJson(users[i]);
        }
        oss << "]";
        HttpResponseHelper::json(resp, 200, 0, "ok", oss.str());
    });
}

// ============ 好友路由 ============
void registerFriendRoutes(HttpServer& http) {
    http.addRoute("POST", "^/api/friend/request/?$",
        [](const muduo::net::HttpRequest& req,
           muduo::net::HttpResponse* resp, const std::smatch&) {
        std::string token = extractJwt(req);
        auth::UserClaim claim;
        if (!auth::JwtManager::instance().verify(token, &claim)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        if (!isUserAlive(claim.userId)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        auto qs = parseQuery(readBody(req));
        int toId = std::stoi(qs["to_user_id"]);
        int reqId = 0;
        std::string err;
        if (!FriendService::instance().sendRequest(claim.userId, toId,
                qs["message"], &reqId, &err)) {
            HttpResponseHelper::json(resp, 200, 400, err);
            return;
        }
        HttpResponseHelper::json(resp, 200, 0, "ok",
            "{\"request_id\":" + std::to_string(reqId) + "}");
    });

    http.addRoute("POST", "^/api/friend/handle/?$",
        [](const muduo::net::HttpRequest& req,
           muduo::net::HttpResponse* resp, const std::smatch&) {
        std::string token = extractJwt(req);
        auth::UserClaim claim;
        if (!auth::JwtManager::instance().verify(token, &claim)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        if (!isUserAlive(claim.userId)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        auto qs = parseQuery(readBody(req));
        int reqId = std::stoi(qs["request_id"]);
        // 支持 action=1 同意 / action=2 拒绝，也兼容 approve=1/0
        bool approve = true;
        if (qs.count("action")) {
            approve = std::stoi(qs["action"]) == 1;
        } else {
            approve = qs["approve"] != "0";
        }
        std::string err;
        if (!FriendService::instance().handleRequest(claim.userId, reqId, approve, &err)) {
            HttpResponseHelper::json(resp, 200, 400, err);
            return;
        }
        HttpResponseHelper::json(resp, 200, 0, approve ? "已同意" : "已拒绝");
    });

    http.addRoute("GET", "^/api/friend/requests/?$",
        [](const muduo::net::HttpRequest& req,
           muduo::net::HttpResponse* resp, const std::smatch&) {
        std::string token = extractJwt(req);
        auth::UserClaim claim;
        if (!auth::JwtManager::instance().verify(token, &claim)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        if (!isUserAlive(claim.userId)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        auto reqs = FriendService::instance().getPendingRequests(claim.userId);
        std::ostringstream oss;
        oss << "[";
        for (size_t i = 0; i < reqs.size(); ++i) {
            if (i > 0) oss << ",";
            oss << FriendService::requestToJson(reqs[i]);
        }
        oss << "]";
        HttpResponseHelper::json(resp, 200, 0, "ok", oss.str());
    });

    http.addRoute("GET", "^/api/friend/list/?$",
        [](const muduo::net::HttpRequest& req,
           muduo::net::HttpResponse* resp, const std::smatch&) {
        std::string token = extractJwt(req);
        auth::UserClaim claim;
        if (!auth::JwtManager::instance().verify(token, &claim)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        if (!isUserAlive(claim.userId)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        auto friends = FriendService::instance().getFriendList(claim.userId);
        std::ostringstream oss;
        oss << "[";
        for (size_t i = 0; i < friends.size(); ++i) {
            if (i > 0) oss << ",";
            oss << FriendService::friendUserToJson(friends[i]);
        }
        oss << "]";
        HttpResponseHelper::json(resp, 200, 0, "ok", oss.str());
    });

    http.addRoute("DELETE", "^/api/friend/remove/?$",
        [](const muduo::net::HttpRequest& req,
           muduo::net::HttpResponse* resp, const std::smatch&) {
        std::string token = extractJwt(req);
        auth::UserClaim claim;
        if (!auth::JwtManager::instance().verify(token, &claim)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        if (!isUserAlive(claim.userId)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        auto qs = parseQuery(req.query());
        int friendId = std::stoi(qs["friend_id"]);
        FriendService::instance().removeFriend(claim.userId, friendId);
        HttpResponseHelper::json(resp, 200, 0, "ok");
    });

    http.addRoute("PUT", "^/api/friend/remark/?$",
        [](const muduo::net::HttpRequest& req,
           muduo::net::HttpResponse* resp, const std::smatch&) {
        std::string token = extractJwt(req);
        auth::UserClaim claim;
        if (!auth::JwtManager::instance().verify(token, &claim)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        if (!isUserAlive(claim.userId)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        auto qs = parseQuery(readBody(req));
        int friendId = std::stoi(qs["friend_id"]);
        FriendService::instance().setRemark(claim.userId, friendId, qs["remark"]);
        HttpResponseHelper::json(resp, 200, 0, "ok");
    });
}

// ============ 消息路由 ============
void registerMessageRoutes(HttpServer& http) {
    http.addRoute("GET", "^/api/message/history/?$",
        [](const muduo::net::HttpRequest& req,
           muduo::net::HttpResponse* resp, const std::smatch&) {
        std::string token = extractJwt(req);
        auth::UserClaim claim;
        if (!auth::JwtManager::instance().verify(token, &claim)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        if (!isUserAlive(claim.userId)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        auto qs = parseQuery(req.query());
        int peerId = std::stoi(qs["peer_id"]);
        int page = qs["page"].empty() ? 1 : std::stoi(qs["page"]);
        int pageSize = qs["page_size"].empty() ? 30 : std::stoi(qs["page_size"]);

        auto msgs = MessageService::instance().getHistory(claim.userId, peerId, page, pageSize);
        std::ostringstream oss;
        oss << "[";
        for (size_t i = 0; i < msgs.size(); ++i) {
            if (i > 0) oss << ",";
            oss << MessageService::toJson(msgs[i]);
        }
        oss << "]";
        MessageService::instance().markAsRead(claim.userId, peerId);
        HttpResponseHelper::json(resp, 200, 0, "ok", oss.str());
    });
}

// ============ 文件 ============
void registerFileRoutes(HttpServer& http) {
    // 注意：muduo HttpRequest 不支持 body 解析，文件上传请走 WebSocket
    // POST /api/file/upload 暂时禁用，改为 WebSocket 二进制上传
    // 见 App.cpp 的 ws "file_upload" 消息处理
    //
    // http.addRoute("POST", "^/api/file/upload/?$", ...)  // 已禁用

    http.addRoute("GET", "^/api/file/download/?$",
        [](const muduo::net::HttpRequest& req,
           muduo::net::HttpResponse* resp, const std::smatch&) {
        std::string token = extractJwt(req);
        auth::UserClaim claim;
        if (!auth::JwtManager::instance().verify(token, &claim)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        if (!isUserAlive(claim.userId)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        auto qs = parseQuery(req.query());
        std::string fileId = qs["file_id"];
        if (fileId.empty() || !FileService::instance().canDownload(claim.userId, fileId)) {
            HttpResponseHelper::json(resp, 200, 403, "无权限下载");
            return;
        }
        FileInfo fi = FileService::instance().getByFileId(fileId);
        std::string path = FileService::instance().getStoredPath(fileId);
        std::ifstream fin(path, std::ios::binary);
        if (!fin.is_open()) {
            HttpResponseHelper::json(resp, 200, 404, "文件不存在");
            return;
        }
        std::string content((std::istreambuf_iterator<char>(fin)),
                            std::istreambuf_iterator<char>());
        resp->setStatusCode(muduo::net::HttpResponse::k200Ok);
        resp->setContentType(fi.contentType.empty() ? "application/octet-stream" : fi.contentType);
        resp->addHeader("Content-Disposition",
            "attachment; filename=\"" + utils::urlEncode(fi.fileName) + "\"");
        resp->addHeader("Content-Length", std::to_string(content.size()));
        resp->setBody(content);
    });
}

// ============ 会话列表 ============
void registerSessionRoutes(HttpServer& http) {
    http.addRoute("GET", "^/api/session/list/?$",
        [](const muduo::net::HttpRequest& req,
           muduo::net::HttpResponse* resp, const std::smatch&) {
        std::string token = extractJwt(req);
        auth::UserClaim claim;
        if (!auth::JwtManager::instance().verify(token, &claim)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        if (!isUserAlive(claim.userId)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        auto convs = SessionService::instance().getConversations(claim.userId);
        std::ostringstream oss;
        oss << "[";
        for (size_t i = 0; i < convs.size(); ++i) {
            if (i > 0) oss << ",";
            oss << SessionService::convToJson(convs[i]);
        }
        oss << "]";
        HttpResponseHelper::json(resp, 200, 0, "ok", oss.str());
    });

    http.addRoute("GET", "^/api/session/unread/?$",
        [](const muduo::net::HttpRequest& req,
           muduo::net::HttpResponse* resp, const std::smatch&) {
        std::string token = extractJwt(req);
        auth::UserClaim claim;
        if (!auth::JwtManager::instance().verify(token, &claim)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        if (!isUserAlive(claim.userId)) {
            HttpResponseHelper::json(resp, 200, 401, "登录已过期");
            return;
        }
        auto qs = parseQuery(req.query());
        if (qs.find("peer_id") != qs.end()) {
            int c = MessageService::instance().getUnreadCount(claim.userId,
                    std::stoi(qs["peer_id"]));
            HttpResponseHelper::json(resp, 200, 0, "ok", "{\"unread\":" + std::to_string(c) + "}");
        } else {
            int c = MessageService::instance().getTotalUnreadCount(claim.userId);
            HttpResponseHelper::json(resp, 200, 0, "ok", "{\"unread\":" + std::to_string(c) + "}");
        }
    });
}

} // namespace webchat
