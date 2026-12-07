#pragma once

#include <vector>
#include <string>
#include <cstdint>

namespace webchat {

// 避免循环依赖，用简单的用户摘要结构体
struct FriendUser {
    int friendId = 0;     // 好友的用户 ID
    std::string username;
    std::string nickname;
    std::string avatar;
    std::string remark;   // 我给好友的备注
    bool online = false;
};

struct FriendRelation {
    int id = 0;
    int userId = 0;
    int friendId = 0;
    std::string remark;
    int status = 0;
    int64_t createdAt = 0;
};

struct FriendRequest {
    int id = 0;
    int fromUserId = 0;
    int toUserId = 0;
    std::string message;
    int status = 0;          // 0=待处理 1=同意 2=拒绝
    int64_t createdAt = 0;
};

class FriendService {
public:
    static FriendService& instance();

    bool sendRequest(int fromUserId, int toUserId, const std::string& msg,
                     int* requestId, std::string* err);

    bool handleRequest(int userId, int requestId, bool approve, std::string* err);

    std::vector<FriendRequest> getPendingRequests(int userId);

    // 好友列表（带在线状态）
    std::vector<FriendUser> getFriendList(int userId);

    bool isFriend(int u1, int u2);

    FriendRelation getRelation(int userId, int friendId);

    bool setRemark(int userId, int friendId, const std::string& remark);

    bool removeFriend(int userId, int friendId);

    static std::string requestToJson(const FriendRequest& r);
    static std::string friendUserToJson(const FriendUser& u);
};

} // namespace webchat
