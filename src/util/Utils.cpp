#include "util/Utils.h"

#include <openssl/rand.h>
#include <openssl/evp.h>
#include <openssl/md5.h>
#include <openssl/sha.h>
#include <ctime>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <algorithm>

namespace webchat {
namespace utils {

std::string randomHex(size_t len) {
    static const char hex[] = "0123456789abcdef";
    std::string result(len, '0');
    std::vector<unsigned char> buf(len);
    if (RAND_bytes(buf.data(), static_cast<int>(len)) != 1) {
        // 退化方案
        for (auto& c : result) c = hex[rand() % 16];
        return result;
    }
    for (size_t i = 0; i < len; ++i) {
        result[i] = hex[buf[i] & 0x0f];
    }
    return result;
}

static std::string hashHelper(const std::string& data, const EVP_MD* md, unsigned int outLen) {
    std::vector<unsigned char> buf(outLen);
    unsigned int len = 0;
    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    EVP_DigestInit_ex(ctx, md, nullptr);
    EVP_DigestUpdate(ctx, data.data(), data.size());
    EVP_DigestFinal_ex(ctx, buf.data(), &len);
    EVP_MD_CTX_free(ctx);

    std::string result;
    result.reserve(len * 2);
    static const char hex[] = "0123456789abcdef";
    for (unsigned int i = 0; i < len; ++i) {
        result.push_back(hex[buf[i] >> 4]);
        result.push_back(hex[buf[i] & 0x0f]);
    }
    return result;
}

std::string md5(const std::string& data) {
    return hashHelper(data, EVP_md5(), MD5_DIGEST_LENGTH);
}

std::string sha256(const std::string& data) {
    return hashHelper(data, EVP_sha256(), SHA256_DIGEST_LENGTH);
}

int64_t nowMs() {
    auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()).count();
}

int64_t nowSec() {
    return nowMs() / 1000;
}

std::string formatTime(int64_t timestamp, const std::string& fmt) {
    std::time_t t = static_cast<std::time_t>(timestamp);
    std::tm tm;
    localtime_r(&t, &tm);
    char buf[64];
    std::strftime(buf, sizeof(buf), fmt.c_str(), &tm);
    return buf;
}

std::string urlEncode(const std::string& s) {
    std::ostringstream oss;
    oss.fill('0');
    oss << std::hex;
    for (unsigned char c : s) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            oss << c;
        } else {
            oss << '%' << std::uppercase << std::setw(2) << (int)c << std::nouppercase;
        }
    }
    return oss.str();
}

std::string urlDecode(const std::string& s) {
    std::string result;
    result.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size()) {
            std::string hex = s.substr(i + 1, 2);
            result += static_cast<char>(std::stoi(hex, nullptr, 16));
            i += 2;
        } else if (s[i] == '+') {
            result += ' ';
        } else {
            result += s[i];
        }
    }
    return result;
}

std::string jsonEscape(const std::string& s) {
    std::string result;
    result.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
            case '"':  result += "\\\""; break;
            case '\\': result += "\\\\"; break;
            case '\n': result += "\\n";  break;
            case '\r': result += "\\r";  break;
            case '\t': result += "\\t";  break;
            case '\b': result += "\\b";  break;
            case '\f': result += "\\f";  break;
            default:   result += c;      break;
        }
    }
    return result;
}

bool isExtensionAllowed(const std::string& filename,
                        const std::vector<std::string>& blacklist) {
    auto dot = filename.rfind('.');
    if (dot == std::string::npos) return true;
    std::string ext = toLower(filename.substr(dot + 1));
    for (const auto& b : blacklist) {
        if (ext == toLower(b)) return false;
    }
    return true;
}

std::string toLower(const std::string& s) {
    std::string r = s;
    std::transform(r.begin(), r.end(), r.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return r;
}

} // namespace utils
} // namespace webchat
