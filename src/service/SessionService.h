#pragma once

#include <vector>
#include <string>
#include <cstdint>

namespace webchat {

// 会话项（用于左侧会话列表）
struct Conversation {
    int peerId = 0;
    std::string peerUsername;
    std::string peerNickname;
    std::string peerAvatar;
    std::string lastMsgContent;
    std::string lastMsgType;   // text / file
    int64_t lastMsgId = 0;
    int64_t lastMsgTime = 0;
    int unreadCount = 0;
    bool online = false;
};

class SessionService {
public:
    static SessionService& instance();

    // 获取当前用户的所有会话（即所有好友的会话列表，按最后消息时间倒序）
    std::vector<Conversation> getConversations(int userId);

    // 获取某个会话的最后一条消息（用于预览）
    bool getLastMessage(int u1, int u2, Conversation* out);

    // 序列化
    static std::string convToJson(const Conversation& c);
};

} // namespace webchat
