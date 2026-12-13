#pragma once

#include <string>
#include <vector>
#include <map>
#include <memory>

namespace webchat {

struct User {
    int id = 0;
    std::string username;
    std::string nickname;
    std::string avatar;
    std::string signature;
    std::string passwordHash;
    int64_t createdAt = 0;
    int64_t updatedAt = 0;
};

class UserService {
public:
    static UserService& instance();

    // 注册用户。nickname 为空时默认用 username。成功返回 true + userId
    bool registerUser(const std::string& username, const std::string& password,
                      const std::string& nickname,
                      int* userId, std::string* err);

    // 登录。成功返回 true + userId
    bool login(const std::string& username, const std::string& password,
               int* userId, std::string* err);

    // 按 id 查询
    bool getById(int id, User* u);

    // 按用户名查询
    bool getByUsername(const std::string& username, User* u);

    // 更新资料（昵称、头像、签名）
    bool updateProfile(int userId, const std::string& nickname,
                       const std::string& avatar, const std::string& signature);

    // 用户名搜索（模糊匹配）
    std::vector<User> searchByUsername(const std::string& keyword, int limit);

    // 序列化为 JSON
    static std::string toJson(const User& u, bool withPassword = false);
};

} // namespace webchat
