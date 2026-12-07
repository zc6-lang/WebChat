#pragma once

#include <mysql.h>
#include <string>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <memory>
#include <functional>

namespace webchat {

// MySQL 连接池，提供线程安全的连接获取与归还
class MySQLPool {
public:
    struct Config {
        std::string host = "127.0.0.1";
        unsigned int port = 3306;
        std::string user = "root";
        std::string password;
        std::string database;
        unsigned int maxConn = 16;
    };

    static MySQLPool& instance();

    bool init(const Config& cfg);
    void shutdown();

    // 获取一个连接（阻塞等待）
    class Conn {
    public:
        Conn(MYSQL* mysql, MySQLPool* pool);
        ~Conn();
        Conn(Conn&& o) noexcept;
        Conn& operator=(Conn&& o) noexcept;
        Conn(const Conn&) = delete;
        Conn& operator=(const Conn&) = delete;

        MYSQL* get() const { return mysql_; }
        operator bool() const { return mysql_ != nullptr; }

    private:
        MYSQL* mysql_ = nullptr;
        MySQLPool* pool_ = nullptr;
    };

    Conn acquire();

    // 简易执行：返回 affected rows，错误写 lastError
    // 同时可通过 lastInsertId 获取 INSERT 的自增 ID（同一连接）
    int exec(const std::string& sql, std::string* lastError = nullptr,
             unsigned long long* lastInsertId = nullptr);

    // 简易查询：每行是 vector<string>
    struct Row {
        std::vector<std::string> fields;
    };
    int query(const std::string& sql, std::vector<Row>* rows,
              std::string* lastError = nullptr);

    const std::string& lastError() const { return lastError_; }

private:
    MySQLPool() = default;
    ~MySQLPool();

    MYSQL* createConnection();
    void recycle(MYSQL* mysql);

    Config cfg_;
    std::mutex mu_;
    std::queue<MYSQL*> pool_;
    std::condition_variable cv_;
    bool inited_ = false;
    std::string lastError_;
};

} // namespace webchat
