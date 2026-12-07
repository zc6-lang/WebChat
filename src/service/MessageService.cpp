#include "service/MessageService.h"
#include "service/FriendService.h"
#include "cache/RedisClient.h"
#include "db/MySQLPool.h"
#include "util/Utils.h"
#include "common/Logger.h"

#include <sstream>
#include <algorithm>

namespace webchat {

MessageService& MessageService::instance() {
    static MessageService inst;
    return inst;
}

int64_t MessageService::sessionIdOf(int a, int b) {
    int lo = std::min(a, b);
    int hi = std::max(a, b);
    // 简单压缩：用大质数偏移避免大数字
    return (int64_t)lo * 1000000LL + hi;
}

int MessageService::sendTextMessage(int from, int to, const std::string& content,
                                     std::string* err) {
    if (from == to) { if (err) *err = "不能给自己发消息"; return 0; }
    if (content.empty()) { if (err) *err = "内容不能为空"; return 0; }
    if ((int)content.size() > 4096) { if (err) *err = "消息过长"; return 0; }

    if (!FriendService::instance().isFriend(from, to)) {
        if (err) *err = "非好友，不能发送消息"; return 0;
    }

    int64_t sid = sessionIdOf(from, to);
    int64_t now = utils::nowSec();
    std::string sql = "INSERT INTO messages(from_user_id,to_user_id,session_id,"
                      "content,msg_type,status,created_at) VALUES("
        + std::to_string(from) + "," + std::to_string(to) + ","
        + std::to_string(sid) + ",'" + content + "','text',0,"
        + std::to_string(now) + ")";
    std::string e;
    if (MySQLPool::instance().exec(sql, &e) < 0) {
        if (err) *err = "发送失败"; return 0;
    }
    std::vector<MySQLPool::Row> rows;
    MySQLPool::instance().query("SELECT LAST_INSERT_ID()", &rows, &e);
    int msgId = rows.empty() ? 0 : std::stoi(rows[0].fields[0]);

    // Redis 记录最后一条消息（会话列表用）
    RedisClient::instance().hset("session:last_msg",
        std::to_string(sid), std::to_string(msgId));

    // 未读数 +1
    RedisClient::instance().incr(
        "unread:" + std::to_string(to) + ":" + std::to_string(from));

    return msgId;
}

int MessageService::sendFileNotification(int from, int to,
                                         const std::string& fileId,
                                         const std::string& fileName,
                                         int64_t fileSize,
                                         std::string* err) {
    if (!FriendService::instance().isFriend(from, to)) {
        if (err) *err = "非好友"; return 0;
    }
    int64_t sid = sessionIdOf(from, to);
    int64_t now = utils::nowSec();

    // extra 字段存 JSON
    std::ostringstream extra;
    extra << "{\"file_id\":\"" << utils::jsonEscape(fileId) << "\","
          << "\"file_name\":\"" << utils::jsonEscape(fileName) << "\","
          << "\"file_size\":" << fileSize << "}";

    std::string sql = "INSERT INTO messages(from_user_id,to_user_id,session_id,"
                      "content,msg_type,extra,status,created_at) VALUES("
        + std::to_string(from) + "," + std::to_string(to) + ","
        + std::to_string(sid) + ",'','file','" + extra.str() + "',0,"
        + std::to_string(now) + ")";
    std::string e;
    if (MySQLPool::instance().exec(sql, &e) < 0) {
        if (err) *err = "发送失败"; return 0;
    }
    std::vector<MySQLPool::Row> rows;
    MySQLPool::instance().query("SELECT LAST_INSERT_ID()", &rows, &e);
    int msgId = rows.empty() ? 0 : std::stoi(rows[0].fields[0]);
    RedisClient::instance().hset("session:last_msg",
        std::to_string(sid), std::to_string(msgId));
    RedisClient::instance().incr(
        "unread:" + std::to_string(to) + ":" + std::to_string(from));
    return msgId;
}

std::vector<ChatMessage> MessageService::getHistory(int u1, int u2,
                                                     int page, int pageSize) {
    std::vector<ChatMessage> out;
    if (page < 1) page = 1;
    if (pageSize <= 0) pageSize = 30;
    int64_t sid = sessionIdOf(u1, u2);
    int offset = (page - 1) * pageSize;

    std::string sql = "SELECT id,from_user_id,to_user_id,session_id,content,"
                      "msg_type,extra,status,created_at FROM messages "
                      "WHERE session_id=" + std::to_string(sid)
                      + " ORDER BY created_at DESC,id DESC "
                      + "LIMIT " + std::to_string(pageSize)
                      + " OFFSET " + std::to_string(offset);
    std::string e;
    std::vector<MySQLPool::Row> rows;
    MySQLPool::instance().query(sql, &rows, &e);

    // 反转，按时间升序返回
    for (auto it = rows.rbegin(); it != rows.rend(); ++it) {
        ChatMessage m;
        const auto& f = it->fields;
        m.id = std::stoi(f[0]);
        m.fromUserId = std::stoi(f[1]);
        m.toUserId = std::stoi(f[2]);
        m.sessionId = std::stoll(f[3]);
        m.content = f[4];
        m.msgType = f[5];
        m.extra = f[6];
        m.status = std::stoi(f[7]);
        m.createdAt = std::stoll(f[8]);
        out.push_back(std::move(m));
    }
    return out;
}

int MessageService::markAsRead(int userId, int peerId) {
    std::string key = "unread:" + std::to_string(userId) + ":" + std::to_string(peerId);
    auto& rc = RedisClient::instance();
    int64_t cnt = rc.llen(key);
    rc.del(key);

    // 同时把数据库中该会话对方发给我的消息标记为已读
    int64_t sid = sessionIdOf(userId, peerId);
    std::string sql = "UPDATE messages SET status=1 "
                      "WHERE session_id=" + std::to_string(sid)
                      + " AND to_user_id=" + std::to_string(userId);
    std::string e;
    MySQLPool::instance().exec(sql, &e);

    return (int)cnt;
}

int MessageService::getUnreadCount(int userId, int peerId) {
    std::string k = "unread:" + std::to_string(userId) + ":" + std::to_string(peerId);
    auto v = RedisClient::instance().get(k);
    if (v.empty()) return 0;
    return std::stoi(v);
}

int MessageService::getTotalUnreadCount(int userId) {
    // V1 简化：遍历好友查 Redis（好友数通常不多）
    auto friends = FriendService::instance().getFriendList(userId);
    int total = 0;
    for (const auto& f : friends) {
        total += getUnreadCount(userId, f.friendId);
    }
    return total;
}

void MessageService::cacheOfflineMessage(int toUserId, const std::string& jsonMsg) {
    std::string key = "offline:" + std::to_string(toUserId);
    RedisClient::instance().lpush(key, jsonMsg);
    RedisClient::instance().expire(key, 7 * 86400);
}

std::vector<std::string> MessageService::popOfflineMessages(int userId) {
    std::string key = "offline:" + std::to_string(userId);
    auto msgs = RedisClient::instance().lrange(key, 0, -1);
    RedisClient::instance().del(key);
    // 反转，LPUSH 后 lrange 是新→旧
    std::reverse(msgs.begin(), msgs.end());
    return msgs;
}

std::string MessageService::toJson(const ChatMessage& m) {
    std::ostringstream oss;
    oss << "{";
    oss << "\"id\":" << m.id << ",";
    oss << "\"from_user_id\":" << m.fromUserId << ",";
    oss << "\"to_user_id\":" << m.toUserId << ",";
    oss << "\"session_id\":" << m.sessionId << ",";
    oss << "\"content\":\"" << utils::jsonEscape(m.content) << "\",";
    oss << "\"msg_type\":\"" << utils::jsonEscape(m.msgType) << "\",";
    oss << "\"extra\":" << (m.extra.empty() ? "null" : m.extra) << ",";
    oss << "\"status\":" << m.status << ",";
    oss << "\"created_at\":" << m.createdAt;
    oss << "}";
    return oss.str();
}

} // namespace webchat
