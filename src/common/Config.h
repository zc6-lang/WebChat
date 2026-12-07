#pragma once

#include <string>
#include <unordered_map>

namespace webchat {

// 全局配置单例，从 webchat.conf 读取
class Config {
public:
    static Config& instance();

    // 加载配置文件
    bool load(const std::string& path);

    // 获取字符串配置
    std::string get(const std::string& key, const std::string& def = "") const;

    // 获取整型配置
    int getInt(const std::string& key, int def = 0) const;

    // 获取布尔配置
    bool getBool(const std::string& key, bool def = false) const;

private:
    Config() = default;
    Config(const Config&) = delete;
    Config& operator=(const Config&) = delete;

    std::unordered_map<std::string, std::string> data_;
};

// 便捷宏
#define CFG webchat::Config::instance()

} // namespace webchat
