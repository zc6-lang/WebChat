#include "db/MySQLPool.h"
#include "common/Logger.h"

#include <muduo/base/Exception.h>
#include <chrono>
#include <thread>

namespace webchat {

MySQLPool& MySQLPool::instance() {
    static MySQLPool inst;
    return inst;
}

bool MySQLPool::init(const Config& cfg) {
    std::lock_guard<std::mutex> lock(mu_);
    if (inited_) return true;
    cfg_ = cfg;

    // 预创建若干连接
    for (unsigned int i = 0; i < cfg.maxConn; ++i) {
        MYSQL* m = createConnection();
        if (!m) {
            WC_ERROR << "MySQLPool: init failed at conn " << i
                     << " error=" << lastError_;
            // 关闭已创建的
            while (!pool_.empty()) {
                MYSQL* c = pool_.front(); pool_.pop();
                mysql_close(c);
            }
            return false;
        }
        pool_.push(m);
    }
    inited_ = true;
    WC_INFO << "MySQLPool: initialized with " << cfg.maxConn << " connections";
    return true;
}

MYSQL* MySQLPool::createConnection() {
    MYSQL* m = mysql_init(nullptr);
    if (!m) {
        lastError_ = "mysql_init failed";
        return nullptr;
    }
    bool reconnect = true;
    mysql_options(m, MYSQL_OPT_RECONNECT, &reconnect);

    if (!mysql_real_connect(m, cfg_.host.c_str(), cfg_.user.c_str(),
                            cfg_.password.c_str(), cfg_.database.c_str(),
                            cfg_.port, nullptr, 0)) {
        lastError_ = mysql_error(m);
        mysql_close(m);
        return nullptr;
    }
    mysql_set_character_set(m, "utf8mb4");
    return m;
}

void MySQLPool::shutdown() {
    std::lock_guard<std::mutex> lock(mu_);
    while (!pool_.empty()) {
        MYSQL* c = pool_.front(); pool_.pop();
        mysql_close(c);
    }
    inited_ = false;
}

MySQLPool::~MySQLPool() {
    shutdown();
}

MySQLPool::Conn::Conn(MYSQL* mysql, MySQLPool* pool)
    : mysql_(mysql), pool_(pool) {}

MySQLPool::Conn::~Conn() {
    if (mysql_ && pool_) pool_->recycle(mysql_);
}

MySQLPool::Conn::Conn(Conn&& o) noexcept
    : mysql_(o.mysql_), pool_(o.pool_) {
    o.mysql_ = nullptr;
    o.pool_ = nullptr;
}

MySQLPool::Conn& MySQLPool::Conn::operator=(Conn&& o) noexcept {
    if (this != &o) {
        if (mysql_ && pool_) pool_->recycle(mysql_);
        mysql_ = o.mysql_; pool_ = o.pool_;
        o.mysql_ = nullptr; o.pool_ = nullptr;
    }
    return *this;
}

MySQLPool::Conn MySQLPool::acquire() {
    std::unique_lock<std::mutex> lock(mu_);
    cv_.wait(lock, [this] { return !pool_.empty(); });
    MYSQL* m = pool_.front(); pool_.pop();
    lock.unlock();
    return Conn(m, this);
}

void MySQLPool::recycle(MYSQL* mysql) {
    // 尝试 ping，断线重连
    if (mysql_ping(mysql) != 0) {
        MYSQL* nm = mysql_init(nullptr);
        if (mysql_real_connect(nm, cfg_.host.c_str(), cfg_.user.c_str(),
                               cfg_.password.c_str(), cfg_.database.c_str(),
                               cfg_.port, nullptr, 0)) {
            mysql_set_character_set(nm, "utf8mb4");
        } else {
            WC_WARN << "MySQLPool: reconnect failed " << mysql_error(nm);
            mysql_close(nm);
            return;
        }
        mysql_close(mysql);
        mysql = nm;
    }
    std::lock_guard<std::mutex> lock(mu_);
    pool_.push(mysql);
    cv_.notify_one();
}

int MySQLPool::exec(const std::string& sql, std::string* lastError,
                    unsigned long long* lastInsertId) {
    auto conn = acquire();
    if (!conn) { if (lastError) *lastError = "no connection"; return -1; }
    if (mysql_real_query(conn.get(), sql.c_str(), static_cast<unsigned long>(sql.size())) != 0) {
        if (lastError) *lastError = mysql_error(conn.get());
        return -1;
    }
    if (lastInsertId) {
        *lastInsertId = mysql_insert_id(conn.get());
    }
    return static_cast<int>(mysql_affected_rows(conn.get()));
}

int MySQLPool::query(const std::string& sql, std::vector<Row>* rows,
                     std::string* lastError) {
    auto conn = acquire();
    if (!conn) { if (lastError) *lastError = "no connection"; return -1; }

    if (mysql_real_query(conn.get(), sql.c_str(), static_cast<unsigned long>(sql.size())) != 0) {
        if (lastError) *lastError = mysql_error(conn.get());
        return -1;
    }
    MYSQL_RES* res = mysql_store_result(conn.get());
    if (!res) {
        if (lastError) *lastError = mysql_error(conn.get());
        return -1;
    }
    MYSQL_FIELD* fields = mysql_fetch_fields(res);
    int nfields = mysql_num_fields(res);

    rows->clear();
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res)) != nullptr) {
        Row r;
        r.fields.reserve(nfields);
        for (int i = 0; i < nfields; ++i) {
            r.fields.push_back(row[i] ? row[i] : "");
        }
        rows->push_back(std::move(r));
    }
    mysql_free_result(res);
    return static_cast<int>(rows->size());
}

} // namespace webchat
