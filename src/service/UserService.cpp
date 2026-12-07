#include "service/UserService.h"
#include "db/MySQLPool.h"
#include "util/Crypto.h"
#include "util/Utils.h"
#include "common/Logger.h"

#include <sstream>

namespace webchat {

UserService& UserService::instance() {
    static UserService inst;
    return inst;
}

bool UserService::registerUser(const std::string& username, const std::string& password,
                                int* userId, std::string* err) {
    if (username.empty() || password.empty()) {
        if (err) *err = "用户名或密码不能为空";
        return false;
    }
    if (username.size() > 32) { if (err) *err = "用户名过长"; return false; }
    if (password.size() < 6)  { if (err) *err = "密码至少 6 位"; return false; }

    // 检查用户名是否已存在
    std::vector<MySQLPool::Row> rows;
    std::string sql = "SELECT id FROM users WHERE username='" + username + "'";
    std::string e;
    MySQLPool::instance().query(sql, &rows, &e);
    if (!rows.empty()) {
        if (err) *err = "用户名已被占用";
        return false;
    }

    std::string pwHash = crypto::hashPassword(password);
    int64_t now = utils::nowSec();

    sql = "INSERT INTO users(username,password_hash,nickname,created_at,updated_at)"
          " VALUES('" + username + "','" + pwHash + "','" + username + "',"
          + std::to_string(now) + "," + std::to_string(now) + ")";
    int r = MySQLPool::instance().exec(sql, &e);
    if (r < 0) {
        WC_ERROR << "registerUser insert fail: " << e;
        if (err) *err = "注册失败，请稍后再试";
        return false;
    }
    // 取 last_insert_id
    auto conn = MySQLPool::instance().acquire();
    if (conn) {
        MYSQL* m = conn.get();
        // 注意：这里 exec 已归还连接，需要重新 insert 才能 last_insert_id
        // 简化处理：单独查询
        std::vector<MySQLPool::Row> lastRows;
        MySQLPool::instance().query(
            "SELECT LAST_INSERT_ID()", &lastRows, &e);
        if (!lastRows.empty()) {
            *userId = std::stoi(lastRows[0].fields[0]);
            return true;
        }
    }
    // 退化：查 id
    MySQLPool::instance().query(
        "SELECT id FROM users WHERE username='" + username + "'", &rows, &e);
    if (!rows.empty()) {
        *userId = std::stoi(rows[0].fields[0]);
        return true;
    }
    return false;
}

bool UserService::login(const std::string& username, const std::string& password,
                         int* userId, std::string* err) {
    User u;
    if (!getByUsername(username, &u)) {
        if (err) *err = "用户名或密码错误";
        return false;
    }
    if (!crypto::verifyPassword(password, u.passwordHash)) {
        if (err) *err = "用户名或密码错误";
        return false;
    }
    *userId = u.id;
    return true;
}

bool UserService::getById(int id, User* u) {
    std::vector<MySQLPool::Row> rows;
    std::string sql = "SELECT id,username,nickname,avatar,signature,password_hash,"
                      "created_at,updated_at FROM users WHERE id=" + std::to_string(id);
    std::string e;
    if (MySQLPool::instance().query(sql, &rows, &e) <= 0) return false;
    const auto& f = rows[0].fields;
    u->id = std::stoi(f[0]);
    u->username = f[1];
    u->nickname = f[2];
    u->avatar = f[3];
    u->signature = f[4];
    u->passwordHash = f[5];
    u->createdAt = std::stoll(f[6]);
    u->updatedAt = std::stoll(f[7]);
    return true;
}

bool UserService::getByUsername(const std::string& username, User* u) {
    std::vector<MySQLPool::Row> rows;
    std::string sql = "SELECT id FROM users WHERE username='" + username + "'";
    std::string e;
    if (MySQLPool::instance().query(sql, &rows, &e) <= 0) return false;
    return getById(std::stoi(rows[0].fields[0]), u);
}

bool UserService::updateProfile(int userId, const std::string& nickname,
                                 const std::string& avatar,
                                 const std::string& signature) {
    int64_t now = utils::nowSec();
    std::string sql = "UPDATE users SET ";
    sql += "nickname='" + nickname + "',";
    sql += "avatar='" + avatar + "',";
    sql += "signature='" + signature + "',";
    sql += "updated_at=" + std::to_string(now);
    sql += " WHERE id=" + std::to_string(userId);
    std::string e;
    return MySQLPool::instance().exec(sql, &e) >= 0;
}

std::vector<User> UserService::searchByUsername(const std::string& keyword, int limit) {
    std::vector<User> out;
    std::vector<MySQLPool::Row> rows;
    std::string sql = "SELECT id FROM users WHERE username LIKE '%"
                      + keyword + "%' LIMIT " + std::to_string(limit);
    std::string e;
    if (MySQLPool::instance().query(sql, &rows, &e) < 0) return out;
    for (const auto& r : rows) {
        User u;
        if (getById(std::stoi(r.fields[0]), &u)) out.push_back(std::move(u));
    }
    return out;
}

std::string UserService::toJson(const User& u, bool withPassword) {
    std::ostringstream oss;
    oss << "{";
    oss << "\"id\":" << u.id << ",";
    oss << "\"username\":\"" << utils::jsonEscape(u.username) << "\",";
    oss << "\"nickname\":\"" << utils::jsonEscape(u.nickname) << "\",";
    oss << "\"avatar\":\"" << utils::jsonEscape(u.avatar) << "\",";
    oss << "\"signature\":\"" << utils::jsonEscape(u.signature) << "\"";
    if (withPassword) {
        oss << ",\"password_hash\":\"" << utils::jsonEscape(u.passwordHash) << "\"";
    }
    oss << "}";
    return oss.str();
}

} // namespace webchat
