#pragma once

#include <string>
#include <vector>
#include <cstdint>

namespace webchat {

struct FileInfo {
    int id = 0;
    std::string fileId;       // 业务唯一 ID
    int uploaderId = 0;
    int receiverId = 0;
    std::string fileName;
    int64_t fileSize = 0;
    std::string contentType;
    std::string md5;
    std::string storedPath;
    int downloadCount = 0;
    int64_t createdAt = 0;
};

class FileService {
public:
    static FileService& instance();

    // 上传文件：保存到磁盘 + 入库。成功返回 FileInfo
    FileInfo upload(int uploaderId, int receiverId,
                    const std::string& fileName,
                    const std::string& contentType,
                    const std::string& contentData,
                    std::string* err);

    // 按 fileId 查询
    FileInfo getByFileId(const std::string& fileId);

    // 校验下载权限（双方）
    bool canDownload(int userId, const std::string& fileId);

    // 获取文件磁盘路径（用于下载）
    std::string getStoredPath(const std::string& fileId);

    // 获取上传根目录
    std::string uploadDir() const { return uploadDir_; }

    // 后缀黑名单
    std::vector<std::string> defaultBlacklist();

private:
    FileService() = default;

    std::string uploadDir_ = WEBCHAT_ROOT "/uploads";
};

} // namespace webchat
