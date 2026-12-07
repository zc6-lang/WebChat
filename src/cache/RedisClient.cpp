#include "cache/RedisClient.h"
#include "common/Logger.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <vector>

namespace webchat {

RedisClient& RedisClient::instance() {
    static RedisClient inst;
    return inst;
}

bool RedisClient::init(const Config& cfg) {
    std::lock_guard<std::mutex> lock(mu_);
    cfg_ = cfg;
    if (ctx_) redisFree(ctx_);
    ctx_ = redisConnect(cfg.host.c_str(), cfg.port);
    if (!ctx_ || ctx_->err) {
        if (ctx_) {
            lastError_ = ctx_->errstr;
            redisFree(ctx_); ctx_ = nullptr;
        } else {
            lastError_ = "redisConnect failed";
        }
        WC_ERROR << "RedisClient::init fail: " << lastError_;
        return false;
    }
    if (!cfg.password.empty()) {
        redisReply* r = (redisReply*)redisCommand(ctx_, "AUTH %s", cfg.password.c_str());
        if (!r || r->type == REDIS_REPLY_ERROR) {
            lastError_ = r ? r->str : "auth reply null";
            freeReplyObject(r);
            redisFree(ctx_); ctx_ = nullptr;
            WC_ERROR << "Redis AUTH fail: " << lastError_;
            return false;
        }
        freeReplyObject(r);
    }
    if (cfg.db != 0) {
        redisReply* r = (redisReply*)redisCommand(ctx_, "SELECT %d", cfg.db);
        freeReplyObject(r);
    }
    WC_INFO << "RedisClient: connected to " << cfg.host << ":" << cfg.port;
    return true;
}

void RedisClient::shutdown() {
    std::lock_guard<std::mutex> lock(mu_);
    if (ctx_) { redisFree(ctx_); ctx_ = nullptr; }
}

redisReply* RedisClient::command(const char* fmt, ...) {
    std::lock_guard<std::mutex> lock(mu_);
    if (!ctx_) return nullptr;
    va_list ap;
    va_start(ap, fmt);
    redisReply* r = (redisReply*)redisvCommand(ctx_, fmt, ap);
    va_end(ap);
    if (!r || r->type == REDIS_REPLY_ERROR) {
        lastError_ = r ? r->str : "null reply";
        freeReplyObject(r);
        return nullptr;
    }
    return r;
}

bool RedisClient::checkReply(redisReply* reply) {
    if (!reply) return false;
    freeReplyObject(reply);
    return true;
}

bool RedisClient::ping() {
    auto r = command("PING");
    freeReplyObject(r);
    return r != nullptr;
}

bool RedisClient::set(const std::string& key, const std::string& value, int ttlSec) {
    redisReply* r;
    if (ttlSec > 0) {
        r = command("SET %b %b EX %d",
                    key.data(), (size_t)key.size(),
                    value.data(), (size_t)value.size(), ttlSec);
    } else {
        r = command("SET %b %b",
                    key.data(), (size_t)key.size(),
                    value.data(), (size_t)value.size());
    }
    freeReplyObject(r);
    return r != nullptr;
}

std::string RedisClient::get(const std::string& key) {
    auto r = command("GET %b", key.data(), (size_t)key.size());
    if (!r) return "";
    std::string v(r->str, r->len);
    freeReplyObject(r);
    return v;
}

bool RedisClient::del(const std::string& key) {
    auto r = command("DEL %b", key.data(), (size_t)key.size());
    bool ok = r != nullptr && r->integer > 0;
    freeReplyObject(r);
    return ok;
}

bool RedisClient::exists(const std::string& key) {
    auto r = command("EXISTS %b", key.data(), (size_t)key.size());
    bool ok = r != nullptr && r->integer > 0;
    freeReplyObject(r);
    return ok;
}

bool RedisClient::expire(const std::string& key, int ttlSec) {
    auto r = command("EXPIRE %b %d", key.data(), (size_t)key.size(), ttlSec);
    bool ok = r != nullptr;
    freeReplyObject(r);
    return ok;
}

long long RedisClient::incr(const std::string& key) {
    auto r = command("INCR %b", key.data(), (size_t)key.size());
    long long v = r ? r->integer : -1;
    freeReplyObject(r);
    return v;
}

long long RedisClient::lpush(const std::string& key, const std::string& value) {
    auto r = command("LPUSH %b %b",
                      key.data(), (size_t)key.size(),
                      value.data(), (size_t)value.size());
    long long v = r ? r->integer : -1;
    freeReplyObject(r);
    return v;
}

long long RedisClient::rpush(const std::string& key, const std::string& value) {
    auto r = command("RPUSH %b %b",
                      key.data(), (size_t)key.size(),
                      value.data(), (size_t)value.size());
    long long v = r ? r->integer : -1;
    freeReplyObject(r);
    return v;
}

std::string RedisClient::lpop(const std::string& key) {
    auto r = command("LPOP %b", key.data(), (size_t)key.size());
    if (!r || r->type != REDIS_REPLY_STRING) {
        if (r) freeReplyObject(r);
        return "";
    }
    std::string v(r->str, r->len);
    freeReplyObject(r);
    return v;
}

long long RedisClient::llen(const std::string& key) {
    auto r = command("LLEN %b", key.data(), (size_t)key.size());
    long long v = r ? r->integer : -1;
    freeReplyObject(r);
    return v;
}

std::vector<std::string> RedisClient::lrange(const std::string& key,
                                              long long start, long long stop) {
    std::vector<std::string> out;
    auto r = command("LRANGE %b %lld %lld",
                     key.data(), (size_t)key.size(), start, stop);
    if (!r || r->type != REDIS_REPLY_ARRAY) {
        if (r) freeReplyObject(r);
        return out;
    }
    for (size_t i = 0; i < r->elements; ++i) {
        auto e = r->element[i];
        if (e->type == REDIS_REPLY_STRING) {
            out.emplace_back(e->str, e->len);
        }
    }
    freeReplyObject(r);
    return out;
}

bool RedisClient::hset(const std::string& key, const std::string& field,
                       const std::string& value) {
    auto r = command("HSET %b %b %b",
                     key.data(), (size_t)key.size(),
                     field.data(), (size_t)field.size(),
                     value.data(), (size_t)value.size());
    freeReplyObject(r);
    return r != nullptr;
}

std::string RedisClient::hget(const std::string& key, const std::string& field) {
    auto r = command("HGET %b %b",
                     key.data(), (size_t)key.size(),
                     field.data(), (size_t)field.size());
    if (!r || r->type != REDIS_REPLY_STRING) {
        if (r) freeReplyObject(r);
        return "";
    }
    std::string v(r->str, r->len);
    freeReplyObject(r);
    return v;
}

} // namespace webchat
