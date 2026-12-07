-- WebChat V1.0 数据库初始化脚本
-- MySQL 8.4 / 5.7+  utf8mb4

CREATE DATABASE IF NOT EXISTS webchat
  DEFAULT CHARACTER SET utf8mb4
  DEFAULT COLLATE utf8mb4_unicode_ci;

USE webchat;

-- ---------- 用户 ----------
CREATE TABLE IF NOT EXISTS users (
  id            INT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
  username      VARCHAR(32) NOT NULL UNIQUE COMMENT '登录用户名',
  password_hash VARCHAR(255) NOT NULL COMMENT 'sha256+salt 哈希',
  nickname      VARCHAR(64) NOT NULL DEFAULT '' COMMENT '昵称',
  avatar        VARCHAR(512) NOT NULL DEFAULT '' COMMENT '头像 URL',
  signature     VARCHAR(255) NOT NULL DEFAULT '' COMMENT '个性签名',
  created_at    BIGINT NOT NULL,
  updated_at    BIGINT NOT NULL,
  INDEX idx_username (username)
) ENGINE=InnoDB;

-- ---------- 好友关系（双向存储） ----------
CREATE TABLE IF NOT EXISTS friends (
  id          INT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
  user_id     INT UNSIGNED NOT NULL,
  friend_id   INT UNSIGNED NOT NULL,
  remark      VARCHAR(64) NOT NULL DEFAULT '' COMMENT '我给好友的备注',
  status      TINYINT NOT NULL DEFAULT 1 COMMENT '1=正常',
  created_at  BIGINT NOT NULL,
  UNIQUE KEY uk_user_friend (user_id, friend_id),
  INDEX idx_friend_id (friend_id)
) ENGINE=InnoDB;

-- ---------- 好友申请 ----------
CREATE TABLE IF NOT EXISTS friend_requests (
  id           INT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
  from_user_id INT UNSIGNED NOT NULL,
  to_user_id   INT UNSIGNED NOT NULL,
  message      VARCHAR(255) NOT NULL DEFAULT '',
  status       TINYINT NOT NULL DEFAULT 0 COMMENT '0=待处理 1=同意 2=拒绝',
  created_at   BIGINT NOT NULL,
  INDEX idx_to_user (to_user_id, status),
  INDEX idx_from_user (from_user_id)
) ENGINE=InnoDB;

-- ---------- 消息 ----------
CREATE TABLE IF NOT EXISTS messages (
  id           BIGINT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
  from_user_id INT UNSIGNED NOT NULL,
  to_user_id   INT UNSIGNED NOT NULL,
  session_id   BIGINT NOT NULL COMMENT '由两边 uid 计算得到的会话 id',
  content      TEXT COMMENT 'text 类型消息内容，file 时为空',
  msg_type     VARCHAR(16) NOT NULL DEFAULT 'text' COMMENT 'text / file',
  extra        TEXT COMMENT '额外信息，如 file 的 json',
  status       TINYINT NOT NULL DEFAULT 0 COMMENT '0=已发送 1=已读',
  created_at   BIGINT NOT NULL,
  INDEX idx_session_time (session_id, created_at),
  INDEX idx_from_user (from_user_id),
  INDEX idx_to_user (to_user_id)
) ENGINE=InnoDB PARTITION BY RANGE (session_id) PARTITIONS 8;

-- ---------- 文件 ----------
CREATE TABLE IF NOT EXISTS files (
  id            INT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
  file_id       CHAR(24) NOT NULL UNIQUE COMMENT '业务唯一 ID',
  uploader_id   INT UNSIGNED NOT NULL,
  receiver_id   INT UNSIGNED NOT NULL,
  file_name     VARCHAR(255) NOT NULL,
  file_size     BIGINT NOT NULL,
  content_type  VARCHAR(128) NOT NULL DEFAULT '',
  md5           CHAR(32) NOT NULL DEFAULT '',
  stored_path   VARCHAR(512) NOT NULL,
  download_count INT NOT NULL DEFAULT 0,
  created_at    BIGINT NOT NULL,
  INDEX idx_uploader (uploader_id),
  INDEX idx_receiver (receiver_id)
) ENGINE=InnoDB;

-- ---------- 初始化管理员（示例：admin/admin123） ----------
-- 实际 hash 通过后端注册接口生成
