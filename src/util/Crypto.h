#pragma once

#include <string>

namespace webchat {
namespace crypto {

// 使用 SHA256 + 随机 salt + 多轮迭代生成密码哈希
// 格式: "sha256$<iterations>$<salt>$<hash>"
//
// V1 简化版：先保证安全可用，后续可替换为真正的 bcrypt
std::string hashPassword(const std::string& plain);

bool verifyPassword(const std::string& plain, const std::string& storedHash);

} // namespace crypto
} // namespace webchat
