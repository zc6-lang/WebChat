#pragma once

#include <string>
#include <map>
#include <jwt-cpp/jwt.h>

namespace webchat {
namespace auth {

struct UserClaim {
    int userId;
    std::string username;
};

class JwtManager {
public:
    static JwtManager& instance();

    // 从配置加载密钥与过期时间，默认 HS256, 7 天
    void init(const std::string& secret, int expireSec = 7 * 86400);

    // 签发
    std::string sign(int userId, const std::string& username) const;

    // 校验并解析。成功返回 true + claim，失败返回 false + 错误信息
    bool verify(const std::string& token, UserClaim* out, std::string* err = nullptr) const;

    const std::string& secret() const { return secret_; }

private:
    JwtManager() = default;

    std::string secret_;
    int expireSec_ = 7 * 86400;
};

} // namespace auth
} // namespace webchat
