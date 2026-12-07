#pragma once

#include <string>
#include <vector>
#include <cstdint>

namespace webchat {
namespace utils {

// 生成指定长度的随机十六进制字符串（用于 token、文件名等）
std::string randomHex(size_t len);

// 计算文件 MD5（使用 OpenSSL EVP）
std::string md5(const std::string& data);

// 计算文件 SHA256
std::string sha256(const std::string& data);

// 时间戳工具
int64_t nowMs();
int64_t nowSec();
std::string formatTime(int64_t timestamp, const std::string& fmt = "%Y-%m-%d %H:%M:%S");

// URL 编码/解码
std::string urlEncode(const std::string& s);
std::string urlDecode(const std::string& s);

// JSON 转义
std::string jsonEscape(const std::string& s);

// 判断后缀是否在黑名单内
bool isExtensionAllowed(const std::string& filename,
                        const std::vector<std::string>& blacklist);

// 转小写
std::string toLower(const std::string& s);

} // namespace utils
} // namespace webchat
