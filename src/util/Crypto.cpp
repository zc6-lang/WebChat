#include "util/Crypto.h"
#include "util/Utils.h"

#include <openssl/evp.h>
#include <openssl/rand.h>
#include <sstream>

namespace webchat {
namespace crypto {

// 迭代次数（越高越慢越安全，V1 固定 10000 次）
static const int kIterations = 10000;
static const int kSaltLen = 16;

static std::string sha256Raw(const std::string& data) {
    std::vector<unsigned char> out(EVP_MAX_MD_SIZE);
    unsigned int len = 0;
    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr);
    EVP_DigestUpdate(ctx, data.data(), data.size());
    EVP_DigestFinal_ex(ctx, out.data(), &len);
    EVP_MD_CTX_free(ctx);
    return std::string(reinterpret_cast<char*>(out.data()), len);
}

static std::string hashIterations(const std::string& plain,
                                  const std::string& salt, int iters) {
    std::string data = plain + salt;
    std::string hash = sha256Raw(data);
    for (int i = 1; i < iters; ++i) {
        hash = sha256Raw(hash + plain + salt);
    }
    // 转为 hex
    std::string hex;
    hex.reserve(hash.size() * 2);
    static const char hx[] = "0123456789abcdef";
    for (unsigned char c : hash) {
        hex.push_back(hx[c >> 4]);
        hex.push_back(hx[c & 0x0f]);
    }
    return hex;
}

std::string hashPassword(const std::string& plain) {
    std::string salt = utils::randomHex(kSaltLen);
    std::string hash = hashIterations(plain, salt, kIterations);
    std::ostringstream oss;
    oss << "sha256$" << kIterations << "$" << salt << "$" << hash;
    return oss.str();
}

bool verifyPassword(const std::string& plain, const std::string& storedHash) {
    // 解析 "sha256$<iters>$<salt>$<hash>"
    size_t p1 = storedHash.find('$');
    if (p1 == std::string::npos) return false;
    size_t p2 = storedHash.find('$', p1 + 1);
    size_t p3 = storedHash.find('$', p2 + 1);
    if (p2 == std::string::npos || p3 == std::string::npos) return false;

    std::string algo = storedHash.substr(0, p1);
    std::string itersStr = storedHash.substr(p1 + 1, p2 - p1 - 1);
    std::string salt = storedHash.substr(p2 + 1, p3 - p2 - 1);
    std::string expected = storedHash.substr(p3 + 1);

    if (algo != "sha256") return false;

    int iters = std::stoi(itersStr);
    std::string actual = hashIterations(plain, salt, iters);
    // 常量时间比较
    if (actual.size() != expected.size()) return false;
    unsigned char diff = 0;
    for (size_t i = 0; i < actual.size(); ++i) {
        diff |= actual[i] ^ expected[i];
    }
    return diff == 0;
}

} // namespace crypto
} // namespace webchat
