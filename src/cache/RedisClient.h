#pragma once

#include <hiredis/hiredis.h>
#include <hiredis/adapters/libevent.h>
#include <string>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <functional>

namespace webchat {

// Redis 简单客户端（同步模式），封装常用命令用于：
//   - 在线状态  SET online:{uid} {connId} EX {ttl}
//   - 离线消息  LPUSH offline:{uid}
//   - 限流     INCR rate:{ip} + EXPIRE
class RedisClient {
public:
    struct Config {
        std::string host = "127.0.0.1";
        int port = 6379;
        std::string password;
        int db = 0;
    };

    static RedisClient& instance();

    bool init(const Config& cfg);
    void shutdown();

    // 基础执行
    bool ping();

    // 字符串
    bool set(const std::string& key, const std::string& value, int ttlSec = -1);
    std::string get(const std::string& key);
    bool del(const std::string& key);
    bool exists(const std::string& key);
    bool expire(const std::string& key, int ttlSec);

    // 计数
    long long incr(const std::string& key);

    // 列表（离线消息）
    long long lpush(const std::string& key, const std::string& value);
    long long rpush(const std::string& key, const std::string& value);
    std::string lpop(const std::string& key);
    // 弹出全部，返回条数
    long long llen(const std::string& key);
    std::vector<std::string> lrange(const std::string& key, long long start, long long stop);

    // Hash
    bool hset(const std::string& key, const std::string& field, const std::string& value);
    std::string hget(const std::string& key, const std::string& field);

    const std::string& lastError() const { return lastError_; }

private:
    RedisClient() = default;
    ~RedisClient() { shutdown(); }

    RedisClient(const RedisClient&) = delete;
    RedisClient& operator=(const RedisClient&) = delete;

    redisReply* command(const char* fmt, ...);
    bool checkReply(redisReply* reply);

    redisContext* ctx_ = nullptr;
    Config cfg_;
    std::mutex mu_;
    std::string lastError_;
};

} // namespace webchat
