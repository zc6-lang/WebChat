#include "service/SessionService.h"
#include "service/FriendService.h"
#include "service/MessageService.h"
#include "service/UserService.h"
#include "cache/RedisClient.h"
#include "db/MySQLPool.h"
#include "util/Utils.h"

#include <algorithm>
#include <sstream>

namespace webchat {

SessionService& SessionService::instance() {
    static SessionService inst;
    return inst;
}

bool SessionService::getLastMessage(int u1, int u2, Conversation* out) {
    int64_t sid = MessageService::sessionIdOf(u1, u2);
    std::string sql = "SELECT id,from_user_id,to_user_id,content,msg_type,extra,created_at "
                      "FROM messages WHERE session_id=" + std::to_string(sid)
                      + " ORDER BY id DESC LIMIT 1";
    std::vector<MySQLPool::Row> rows;
    std::string e;
    if (MySQLPool::instance().query(sql, &rows, &e) <= 0) return false;

    const auto& f = rows[0].fields;
    out->lastMsgId = std::stoll(f[0]);
    out->lastMsgContent = f[3];
    out->lastMsgType = f[4];
    // file 类型显示文件名
    if (out->lastMsgType == "file" && !f[5].empty()) {
        // 简化：extra 是 {"file_name":"xxx","file_size":N}
        // 粗略提取 file_name
        auto pos = f[5].find("\"file_name\":\"");
        if (pos != std::string::npos) {
            pos += 13;
            auto end = f[5].find('"', pos);
            if (end != std::string::npos) {
                out->lastMsgContent = "[文件] " + f[5].substr(pos, end - pos);
            } else {
                out->lastMsgContent = "[文件]";
            }
        } else {
            out->lastMsgContent = "[文件]";
        }
    }
    out->lastMsgTime = std::stoll(f[6]);
    return true;
}

std::vector<Conversation> SessionService::getConversations(int userId) {
    auto friends = FriendService::instance().getFriendList(userId);
    std::vector<Conversation> out;
    for (const auto& f : friends) {
        Conversation c;
        c.peerId = f.friendId;
        c.peerUsername = f.username;
        c.peerNickname = f.nickname;
        c.peerAvatar = f.avatar;
        c.online = f.online;
        c.unreadCount = MessageService::instance().getUnreadCount(userId, f.friendId);
        getLastMessage(userId, f.friendId, &c);
        out.push_back(std::move(c));
    }
    // 按最后消息时间倒序（无消息的放后面）
    std::sort(out.begin(), out.end(), [](const Conversation& a, const Conversation& b) {
        return a.lastMsgTime > b.lastMsgTime;
    });
    return out;
}

std::string SessionService::convToJson(const Conversation& c) {
    std::ostringstream oss;
    oss << "{";
    oss << "\"peer_id\":" << c.peerId << ",";
    oss << "\"peer_username\":\"" << utils::jsonEscape(c.peerUsername) << "\",";
    oss << "\"peer_nickname\":\"" << utils::jsonEscape(c.peerNickname) << "\",";
    oss << "\"peer_avatar\":\"" << utils::jsonEscape(c.peerAvatar) << "\",";
    oss << "\"last_msg_content\":\"" << utils::jsonEscape(c.lastMsgContent) << "\",";
    oss << "\"last_msg_type\":\"" << utils::jsonEscape(c.lastMsgType) << "\",";
    oss << "\"last_msg_id\":" << c.lastMsgId << ",";
    oss << "\"last_msg_time\":" << c.lastMsgTime << ",";
    oss << "\"unread_count\":" << c.unreadCount << ",";
    oss << "\"online\":" << (c.online ? "true" : "false");
    oss << "}";
    return oss.str();
}

} // namespace webchat
