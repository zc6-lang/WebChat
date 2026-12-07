#pragma once

#include <vector>
#include <string>
#include <cstdint>

namespace webchat {

struct ChatMessage {
    int id = 0;
    int fromUserId = 0;
    int toUserId = 0;
    int sessionId = 0;
    std::string content;
    std::string msgType;   // text / file
    std::string extra;     // 如文件的 file_id
    int status = 0;        // 0=已发送 1=已读
    int64_t createdAt = 0;
};

class MessageService {
public:
    static MessageService& instance();

    // 发送消息，成功返回 messageId
    int sendTextMessage(int fromUserId, int toUserId, const std::string& content,
                        std::string* err);

    int sendFileNotification(int fromUserId, int toUserId,
                              const std::string& fileId, const std::string& fileName,
                              int64_t fileSize, std::string* err);

    // 查询双方的所有消息（按会话）
    std::vector<ChatMessage> getHistory(int u1, int u2, int page, int pageSize);

    // 标记会话为已读（调用者打开会话时）
    int markAsRead(int userId, int peerId);

    // 获取未读数
    int getUnreadCount(int userId, int peerId);
    int getTotalUnreadCount(int userId);

    // 计算会话 ID（小id + "_" + 大id）
    static int64_t sessionIdOf(int a, int b);

    // Redis 离线消息存取
    void cacheOfflineMessage(int toUserId, const std::string& jsonMsg);
    std::vector<std::string> popOfflineMessages(int userId);

    // 序列化
    static std::string toJson(const ChatMessage& m);
};

} // namespace webchat
