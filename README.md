# WebChat V1.0

基于 muduo 网络库实现的一对一网页私聊服务端。

## 技术栈

| 组件 | 技术 |
|------|------|
| 网络框架 | muduo (C++17) |
| HTTP | muduo 内置 HttpServer + 自扩展路由 |
| WebSocket | RFC 6455 自实现（握手 + 二进制帧 + 心跳保活） |
| 持久化 | MySQL 8.4（连接池，utf8mb4） |
| 缓存 | Redis（在线状态、离线消息、未读数、限流） |
| 鉴权 | JWT (HS256, jwt-cpp header-only) |
| 密码 | SHA256 + salt + 10000 轮迭代 |
| 加密 | OpenSSL 3.5 |
| 构建 | CMake 4.x + Ninja/Make |

## 项目结构

```
WebChat/
├── CMakeLists.txt          # 顶层构建文件
├── README.md
├── config/
│   └── webchat.conf       # 运行时配置
├── sql/
│   └── schema.sql          # MySQL 初始化脚本
├── scripts/
│   ├── build.sh            # 一键构建
│   ├── start.sh            # 一键启动（需手动准备 MySQL/Redis）
│   └── run.sh              # ⭐ 推荐：一键装依赖 + 重置 root + 起服务
├── uploads/                # 文件上传目录（git 忽略内容）
├── docs/                   # 文档
├── deps/                   # 本地依赖库（.deb 解压 + 符号链接）
│   └── jwt-cpp/            # header-only JWT
├── build/                  # CMake 构建输出
└── src/
    ├── main.cpp            # 程序入口
    ├── App.h / App.cpp     # 应用主控（初始化 + 串起所有模块）
    ├── common/             # 通用模块
    │   ├── Config.h/.cpp   # INI 风格配置文件解析
    │   └── Logger.h        # 日志宏（封装 muduo LOG）
    ├── db/
    │   └── MySQLPool.h/.cpp    # 线程安全连接池（条件变量同步）
    ├── cache/
    │   └── RedisClient.h/.cpp  # hiredis 同步封装
    ├── http/
    │   ├── HttpServer.h/.cpp   # 路由框架（正则匹配 method + path）
    │   ├── ResponseHelper.h/.cpp
    │   └── handlers/Handlers.cpp  # 所有 HTTP 路由注册
    ├── ws/
    │   └── WebSocketServer.h/.cpp  # WebSocket RFC 6455 自实现
    ├── service/            # 业务逻辑层
    │   ├── UserService.h/.cpp      # 注册/登录/资料
    │   ├── FriendService.h/.cpp    # 好友申请/列表/备注/删除
    │   ├── MessageService.h/.cpp   # 消息发送/历史/离线/未读
    │   ├── FileService.h/.cpp      # 文件上传/下载鉴权
    │   └── SessionService.h/.cpp   # 会话列表 + 最后消息预览
    └── util/
        ├── Utils.h/.cpp      # 随机串、MD5、URL 编码等
        ├── Crypto.h/.cpp     # SHA256 密码哈希
        └── JwtAuth.h/.cpp    # JWT 签发与校验
```

## 数据库表

| 表 | 说明 |
|----|------|
| users | 用户账号（username + password_hash + 昵称/头像/签名） |
| friends | 好友关系（双向存储，带备注） |
| friend_requests | 好友申请（pending → accept/reject） |
| messages | 消息（按 session_id 分区，text/file 类型） |
| files | 文件记录（file_id + 磁盘路径 + 双方鉴权） |

初始化：
```bash
mysql -u root < sql/schema.sql
```

## Redis Key 约定

| Key | 类型 | 说明 |
|-----|------|------|
| `online:{uid}` | string | 用户在线标记，TTL 心跳超时 |
| `offline:{uid}` | list | 用户离线期间收到的消息 JSON |
| `unread:{uid}:{peerId}` | string | 会话未读数 |
| `session:last_msg` | hash | 每个会话的最后一条消息 ID |

## HTTP API（GET + query string）

所有响应 `application/json; charset=utf-8`，格式 `{code, msg, data}`。

| Method | Path | 说明 | 认证 |
|--------|------|------|------|
| GET | `/api/user/me` | 当前用户资料 | ✅ |
| GET | `/api/user/search?keyword=` | 用户名模糊搜索 | ✅ |
| GET | `/api/friend/list` | 好友列表（带在线状态） | ✅ |
| GET | `/api/friend/requests` | 我收到的待处理好友申请 | ✅ |
| GET | `/api/message/history?peer_id=&page=&page_size=` | 历史聊天记录（分页），同时清未读 | ✅ |
| GET | `/api/session/list` | 会话列表 + 最后消息预览 | ✅ |
| GET | `/api/session/unread?peer_id=` | 未读数（不传 peer_id 为总数） | ✅ |
| GET | `/api/file/download?file_id=` | 下载文件（鉴权：必须是发送方或接收方） | ✅ |

请求头：`Authorization: Bearer <JWT>`

> **注意**：muduo HttpRequest 不解析 body，所有 POST 写操作走 **WebSocket**。

## WebSocket 协议

连接：`ws://host:8081/ws`

### 消息帧格式
```json
{"type": "action", "...": "..."}
```

### auth —— 鉴权
```json
{"type": "auth", "token": "<JWT>"}
```
→ 服务端回复 `{"type": "auth_ok", "user_id": N}` 或推送离线消息

### register —— 注册
```json
{"type": "register", "username": "xxx", "password": "yyy"}
```

### login —— 登录
```json
{"type": "login", "username": "xxx", "password": "yyy"}
```
→ 回复 `{"type": "login_ok", "token": "...", "user": {...}}`

### chat —— 发文字消息
```json
{"type": "chat", "to_user_id": 123, "content": "hello"}
```
→ 服务端入库 + 推送对方 + 回显自己；对方离线时进 Redis

### file_upload —— 文件上传（二进制帧 + JSON 元数据）
1. 先发 text 帧 `{"type": "file_meta", "to_user_id": 123, "file_name": "a.png", "file_size": 12345}`
2. 再发 binary 帧（文件内容）
3. 回复 `{"type": "file_upload_ok", "file_id": "..."}` 或 `{"type": "error", "msg": "..."}`

### friend_request —— 发送好友申请
```json
{"type": "friend_request", "to_user_id": 456, "message": "hi"}
```

### friend_handle —— 同意/拒绝好友申请
```json
{"type": "friend_handle", "request_id": 789, "approve": true}
```

### profile_update —— 修改资料
```json
{"type": "profile_update", "nickname": "新昵称", "avatar": "url", "signature": "签名"}
```

### 服务端主动推送
| type | 说明 |
|------|------|
| `chat` | 收到新消息 |
| `offline_msgs` | 登录后补发的离线消息 |
| `pong` | 心跳回复 |
| `error` | 通用错误 |

### 心跳
客户端定时发送 `{"type": "ping"}`，服务端回复 `{"type": "pong"}`。
服务端同时有 30s 间隔的空闲检测，超过 90s 无帧则关闭连接。

## 依赖安装

项目在本地已预先下载了 .deb 包并解压到 `deps/` 目录。如果需要重新准备：

```bash
# 下载系统库
apt-get download libmysqlclient-dev libhiredis-dev libssl-dev
mkdir -p deps/usr/lib/x86_64-linux-gnu deps/usr/include
for f in *.deb; do dpkg-deb -x "$f" deps/; done

# 创建缺失的符号链接（系统开发包未安装时）
ln -sf /usr/lib/x86_64-linux-gnu/libssl.so.3  deps/usr/lib/x86_64-linux-gnu/libssl.so
ln -sf /usr/lib/x86_64-linux-gnu/libcrypto.so.3 deps/usr/lib/x86_64-linux-gnu/libcrypto.so
ln -sf /usr/lib/x86_64-linux-gnu/libzstd.so.1 deps/usr/lib/x86_64-linux-gnu/libzstd.so

# header-only JWT
git clone --depth=1 https://github.com/Thalhammer/jwt-cpp.git deps/jwt-cpp
```

**系统要求**
- muduo 源码 + 已编译（`/home/luobin/muduo`）
- OpenSSL 3.x（动态库）
- libzstd
- boost（muduo 依赖）

## 构建

```bash
cd WebChat
./scripts/build.sh
```

二进制输出：`build/webchat_server`

## 运行

### ⭐ 推荐：一键启动脚本

```bash
bash scripts/run.sh
```
自动做 5 件事：检查并拉起 MySQL/Redis → 跳过 root 密码 → 导入 schema.sql → 清空配置里的 MySQL password → 起服务。只需一次 sudo 密码。

### 手动步骤

1. 修改 `config/webchat.conf` 中的 MySQL / Redis / JWT 密钥
2. 确保 MySQL 和 Redis 已启动
3. 初始化数据库：`mysql -u root < sql/schema.sql`
4. 启动：
```bash
./scripts/start.sh
# 或指定配置文件
./build/webchat_server config/webchat.conf
```

默认端口：
- HTTP：`0.0.0.0:8080`
- WebSocket：`0.0.0.0:8081`

## V1 明确不做

- 群聊、语音视频
- 消息撤回、已读回执
- 端到端加密
- 分片 / 断点续传
- 管理员后台、举报、敏感词过滤
- 消息转发、表情包

## 开发记录

| 日期 | 版本 | 变更 |
|------|------|------|
| 2026-12-07 | v1.0 | 第一版完整实现（42 源文件，~3840 行） |
| 2026-12-08 | v1.0 | 启动联调修复：schema 分区语法、HTTP query 参数传递、LAST_INSERT_ID 跨连接失效、MySQLPool::exec 新增 lastInsertId out 参数 |
