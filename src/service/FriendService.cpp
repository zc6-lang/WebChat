#include "service/FriendService.h"
#include "service/UserService.h"
#include "cache/RedisClient.h"
#include "db/MySQLPool.h"
#include "util/Utils.h"
#include "common/Logger.h"

#include <sstream>

namespace webchat {

FriendService& FriendService::instance() {
    static FriendService inst;
    return inst;
}

bool FriendService::sendRequest(int fromUserId, int toUserId,
                                 const std::string& msg,
                                 int* requestId, std::string* err) {
    if (fromUserId == toUserId) { if (err) *err = "不能添加自己"; return false; }
    // 检查是否已是好友
    if (isFriend(fromUserId, toUserId)) {
        if (err) *err = "已经是好友"; return false;
    }
    // 检查是否有未处理的申请
    std::vector<MySQLPool::Row> rows;
    std::string sql = "SELECT id FROM friend_requests WHERE from_user_id="
        + std::to_string(fromUserId) + " AND to_user_id="
        + std::to_string(toUserId) + " AND status=0";
    std::string e;
    if (MySQLPool::instance().query(sql, &rows, &e) > 0) {
        if (err) *err = "已发送过申请，等待对方处理"; return false;
    }

    int64_t now = utils::nowSec();
    sql = "INSERT INTO friend_requests(from_user_id,to_user_id,message,status,created_at)"
          " VALUES(" + std::to_string(fromUserId) + ","
          + std::to_string(toUserId) + ",'" + msg + "',0,"
          + std::to_string(now) + ")";
    if (MySQLPool::instance().exec(sql, &e) < 0) {
        if (err) *err = "发送失败"; return false;
    }
    MySQLPool::instance().query("SELECT LAST_INSERT_ID()", &rows, &e);
    if (!rows.empty()) *requestId = std::stoi(rows[0].fields[0]);
    return true;
}

bool FriendService::handleRequest(int userId, int requestId, bool approve,
                                   std::string* err) {
    std::vector<MySQLPool::Row> rows;
    std::string sql = "SELECT from_user_id,to_user_id,status FROM friend_requests WHERE id="
        + std::to_string(requestId);
    std::string e;
    if (MySQLPool::instance().query(sql, &rows, &e) <= 0) {
        if (err) *err = "申请不存在"; return false;
    }
    int fromId = std::stoi(rows[0].fields[0]);
    int toId   = std::stoi(rows[0].fields[1]);
    int status = std::stoi(rows[0].fields[2]);
    if (toId != userId) { if (err) *err = "无权限"; return false; }
    if (status != 0)    { if (err) *err = "已处理"; return false; }

    int64_t now = utils::nowSec();
    sql = "UPDATE friend_requests SET status=" + std::to_string(approve ? 1 : 2)
        + " WHERE id=" + std::to_string(requestId);
    MySQLPool::instance().exec(sql, &e);

    if (!approve) return true;

    // 双向插入好友关系
    sql = "INSERT INTO friends(user_id,friend_id,status,created_at) VALUES"
          "(" + std::to_string(fromId) + "," + std::to_string(toId) + ",1,"
          + std::to_string(now) + "),"
          "(" + std::to_string(toId) + "," + std::to_string(fromId) + ",1,"
          + std::to_string(now) + ")";
    MySQLPool::instance().exec(sql, &e);
    return true;
}

std::vector<FriendRequest> FriendService::getPendingRequests(int userId) {
    std::vector<FriendRequest> out;
    std::vector<MySQLPool::Row> rows;
    std::string sql = "SELECT id,from_user_id,to_user_id,message,status,created_at "
                      "FROM friend_requests WHERE to_user_id="
        + std::to_string(userId) + " AND status=0 ORDER BY created_at DESC";
    std::string e;
    if (MySQLPool::instance().query(sql, &rows, &e) < 0) return out;
    for (const auto& r : rows) {
        FriendRequest fr;
        fr.id = std::stoi(r.fields[0]);
        fr.fromUserId = std::stoi(r.fields[1]);
        fr.toUserId = std::stoi(r.fields[2]);
        fr.message = r.fields[3];
        fr.status = std::stoi(r.fields[4]);
        fr.createdAt = std::stoll(r.fields[5]);
        out.push_back(fr);
    }
    return out;
}

std::vector<FriendUser> FriendService::getFriendList(int userId) {
    std::vector<FriendUser> out;
    std::vector<MySQLPool::Row> rows;
    std::string sql = "SELECT f.friend_id,f.remark,u.username,u.nickname,u.avatar "
                      "FROM friends f JOIN users u ON u.id=f.friend_id "
                      "WHERE f.user_id=" + std::to_string(userId)
                      + " AND f.status=1 ORDER BY f.created_at DESC";
    std::string e;
    if (MySQLPool::instance().query(sql, &rows, &e) < 0) return out;
    for (const auto& r : rows) {
        FriendUser fu;
        fu.friendId = std::stoi(r.fields[0]);
        fu.remark = r.fields[1];
        fu.username = r.fields[2];
        fu.nickname = r.fields[3];
        fu.avatar = r.fields[4];
        fu.online = RedisClient::instance().exists(
            "online:" + std::to_string(fu.friendId));
        out.push_back(fu);
    }
    return out;
}

bool FriendService::isFriend(int u1, int u2) {
    std::vector<MySQLPool::Row> rows;
    std::string sql = "SELECT 1 FROM friends WHERE user_id="
        + std::to_string(u1) + " AND friend_id=" + std::to_string(u2)
        + " AND status=1";
    std::string e;
    return MySQLPool::instance().query(sql, &rows, &e) > 0;
}

FriendRelation FriendService::getRelation(int userId, int friendId) {
    FriendRelation r;
    std::vector<MySQLPool::Row> rows;
    std::string sql = "SELECT id,user_id,friend_id,remark,status,created_at "
                      "FROM friends WHERE user_id=" + std::to_string(userId)
                      + " AND friend_id=" + std::to_string(friendId);
    std::string e;
    if (MySQLPool::instance().query(sql, &rows, &e) > 0) {
        r.id = std::stoi(rows[0].fields[0]);
        r.userId = std::stoi(rows[0].fields[1]);
        r.friendId = std::stoi(rows[0].fields[2]);
        r.remark = rows[0].fields[3];
        r.status = std::stoi(rows[0].fields[4]);
        r.createdAt = std::stoll(rows[0].fields[5]);
    }
    return r;
}

bool FriendService::setRemark(int userId, int friendId, const std::string& remark) {
    std::string sql = "UPDATE friends SET remark='" + remark
        + "' WHERE user_id=" + std::to_string(userId)
        + " AND friend_id=" + std::to_string(friendId);
    std::string e;
    return MySQLPool::instance().exec(sql, &e) >= 0;
}

bool FriendService::removeFriend(int userId, int friendId) {
    std::string sql = "DELETE FROM friends WHERE "
                      "(user_id=" + std::to_string(userId)
                      + " AND friend_id=" + std::to_string(friendId) + ") OR "
                      "(user_id=" + std::to_string(friendId)
                      + " AND friend_id=" + std::to_string(userId) + ")";
    std::string e;
    return MySQLPool::instance().exec(sql, &e) >= 0;
}

std::string FriendService::requestToJson(const FriendRequest& r) {
    std::ostringstream oss;
    oss << "{";
    oss << "\"id\":" << r.id << ",";
    oss << "\"from_user_id\":" << r.fromUserId << ",";
    oss << "\"to_user_id\":" << r.toUserId << ",";
    oss << "\"message\":\"" << utils::jsonEscape(r.message) << "\",";
    oss << "\"status\":" << r.status << ",";
    oss << "\"created_at\":" << r.createdAt;
    oss << "}";
    return oss.str();
}

std::string FriendService::friendUserToJson(const FriendUser& u) {
    std::ostringstream oss;
    oss << "{";
    oss << "\"friend_id\":" << u.friendId << ",";
    oss << "\"username\":\"" << utils::jsonEscape(u.username) << "\",";
    oss << "\"nickname\":\"" << utils::jsonEscape(u.nickname) << "\",";
    oss << "\"avatar\":\"" << utils::jsonEscape(u.avatar) << "\",";
    oss << "\"remark\":\"" << utils::jsonEscape(u.remark) << "\",";
    oss << "\"online\":" << (u.online ? "true" : "false");
    oss << "}";
    return oss.str();
}

} // namespace webchat
