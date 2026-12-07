#include "service/FileService.h"
#include "service/FriendService.h"
#include "db/MySQLPool.h"
#include "util/Utils.h"
#include "common/Config.h"
#include "common/Logger.h"

#include <fstream>
#include <sstream>
#include <sys/stat.h>

namespace webchat {

FileService& FileService::instance() {
    static FileService inst;
    return inst;
}

std::vector<std::string> FileService::defaultBlacklist() {
    return {
        "exe", "bat", "cmd", "com", "pif", "scr", "msi", "dll",
        "vbs", "js", "jsp", "asp", "aspx", "php", "sh",
        "hta", "chm", "jar", "msword", "ps1",
        "dat", "reg", "gadget"
    };
}

FileInfo FileService::upload(int uploaderId, int receiverId,
                              const std::string& fileName,
                              const std::string& contentType,
                              const std::string& contentData,
                              std::string* err) {
    FileInfo empty;

    // 校验好友关系
    if (uploaderId == receiverId) { if (err) *err = "不能给自己发文件"; return empty; }
    if (!FriendService::instance().isFriend(uploaderId, receiverId)) {
        if (err) *err = "非好友，不能发送文件"; return empty;
    }

    // 大小限制
    int64_t maxSize = CFG.getInt("file.max_size_mb", 50) * 1024 * 1024LL;
    if ((int64_t)contentData.size() > maxSize) {
        if (err) *err = "文件过大"; return empty;
    }

    // 后缀黑名单
    if (!utils::isExtensionAllowed(fileName, defaultBlacklist())) {
        if (err) *err = "不允许的文件类型"; return empty;
    }

    // 生成 fileId
    std::string fileId = utils::randomHex(12);
    std::string md5 = utils::md5(contentData);

    // 保存文件（按日期 + 前两位 hash 分目录）
    std::string dateDir = utils::formatTime(utils::nowSec(), "%Y%m");
    std::string subDir = uploadDir_ + "/" + dateDir + "/" + fileId.substr(0, 2);
    mkdir(uploadDir_.c_str(), 0755);
    mkdir((uploadDir_ + "/" + dateDir).c_str(), 0755);
    mkdir(subDir.c_str(), 0755);

    std::string storedPath = subDir + "/" + fileId;
    std::ofstream fout(storedPath, std::ios::binary);
    if (!fout) { if (err) *err = "文件保存失败"; return empty; }
    fout.write(contentData.data(), contentData.size());
    fout.close();

    // 入库
    int64_t now = utils::nowSec();
    std::string safeName = fileName;
    std::string sql = "INSERT INTO files(file_id,uploader_id,receiver_id,file_name,"
                      "file_size,content_type,md5,stored_path,created_at) VALUES('"
        + fileId + "'," + std::to_string(uploaderId) + "," + std::to_string(receiverId)
        + ",'" + safeName + "'," + std::to_string(contentData.size()) + ",'"
        + contentType + "','" + md5 + "','" + storedPath + "',"
        + std::to_string(now) + ")";
    std::string e;
    if (MySQLPool::instance().exec(sql, &e) < 0) {
        WC_ERROR << "FileService::upload db fail: " << e;
        remove(storedPath.c_str());
        if (err) *err = "上传失败";
        return empty;
    }
    std::vector<MySQLPool::Row> rows;
    MySQLPool::instance().query("SELECT LAST_INSERT_ID()", &rows, &e);

    FileInfo fi;
    fi.id = rows.empty() ? 0 : std::stoi(rows[0].fields[0]);
    fi.fileId = fileId;
    fi.uploaderId = uploaderId;
    fi.receiverId = receiverId;
    fi.fileName = fileName;
    fi.fileSize = (int64_t)contentData.size();
    fi.contentType = contentType;
    fi.md5 = md5;
    fi.storedPath = storedPath;
    fi.createdAt = now;
    return fi;
}

FileInfo FileService::getByFileId(const std::string& fileId) {
    FileInfo fi;
    std::vector<MySQLPool::Row> rows;
    std::string sql = "SELECT id,file_id,uploader_id,receiver_id,file_name,"
                      "file_size,content_type,md5,stored_path,created_at "
                      "FROM files WHERE file_id='" + fileId + "'";
    std::string e;
    if (MySQLPool::instance().query(sql, &rows, &e) <= 0) return fi;
    const auto& f = rows[0].fields;
    fi.id = std::stoi(f[0]);
    fi.fileId = f[1];
    fi.uploaderId = std::stoi(f[2]);
    fi.receiverId = std::stoi(f[3]);
    fi.fileName = f[4];
    fi.fileSize = std::stoll(f[5]);
    fi.contentType = f[6];
    fi.md5 = f[7];
    fi.storedPath = f[8];
    fi.createdAt = std::stoll(f[9]);
    return fi;
}

bool FileService::canDownload(int userId, const std::string& fileId) {
    FileInfo fi = getByFileId(fileId);
    if (fi.id == 0) return false;
    return userId == fi.uploaderId || userId == fi.receiverId;
}

std::string FileService::getStoredPath(const std::string& fileId) {
    FileInfo fi = getByFileId(fileId);
    return fi.storedPath;
}

} // namespace webchat
