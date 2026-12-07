# WebChat V1.0 接口文档

> **版本**: v1.0 (2026-12-08)
> **服务端口**: HTTP `0.0.0.0:8080`, WebSocket `0.0.0.0:8081`
> **Base URL**: `http://{host}:8080`

---

## 通用约定

### 认证方式

所有需要鉴权的接口在 HTTP Header 里带 JWT：

```
Authorization: Bearer eyJhbGciOiJIUzI1NiIs...
```

JWT 由登录/注册接口返回，默认有效期 7 天。

### 统一响应格式

所有 HTTP 接口返回 HTTP 200，业务状态码写在 JSON body 里：

```json
{
  "code": 0,
  "msg": "ok",
  "data": { ... }
}
```

| code | 含义 |
|------|------|
| 0 | 成功 |
| 400 | 参数错误 / 业务不允许 |
| 401 | 未登录 / token 过期 |
| 403 | 无权限 |
| 404 | 资源不存在 |
| 500 | 服务端错误 |

### 参数传递

- **GET / DELETE**: 参数放 URL query string，如 `?keyword=hello&page=1`
- **POST / PUT**: muduo 不解析 body，**参数也放 URL query string**
- WebSocket: 参数放 JSON payload

### 时间戳

所有时间为 Unix 秒级时间戳，示例：`1796661780`

### 分页

默认 `page=1`, `page_size=30`

---

## 一、用户模块

### 1.1 注册

```
POST /api/user/register
```

**参数**（URL query）:

| 参数 | 类型 | 必填 | 说明 |
|------|------|------|------|
| username | string | ✅ | 3-32 字符 |
| password | string | ✅ | 最少 6 字符 |
| nickname | string | ❌ | 默认同 username |

**成功响应**:

```json
{
  "code": 0,
  "msg": "ok",
  "data": {
    "user_id": 1,
    "token": "eyJhbGciOiJIUzI1NiIs..."
  }
}
```

**错误码**: `400` 用户名或密码不能为空 / 用户名已被占用

---

### 1.2 登录

```
POST /api/user/login
```

**参数**（URL query）:

| 参数 | 类型 | 必填 | 说明 |
|------|------|------|------|
| username | string | ✅ | |
| password | string | ✅ | |

**成功响应**:

```json
{
  "code": 0,
  "msg": "ok",
  "data": {
    "token": "eyJhbGciOiJIUzI1NiIs...",
    "user": {
      "id": 1,
      "username": "alice",
      "nickname": "Alice酱",
      "avatar": "",
      "signature": ""
    }
  }
}
```

**错误码**: `401` 用户名或密码错误

---

### 1.3 拉取当前用户信息

```
GET /api/user/me
Authorization: Bearer {token}
```

**成功响应**:

```json
{
  "code": 0,
  "msg": "ok",
  "data": {
    "id": 1,
    "username": "alice",
    "nickname": "Alice酱",
    "avatar": "",
    "signature": ""
  }
}
```

**错误码**: `401` 登录已过期 / `404` 用户不存在

---

### 1.4 修改个人资料

```
PUT /api/user/profile
Authorization: Bearer {token}
```

**参数**（URL query，空串表示不修改）:

| 参数 | 类型 | 必填 | 说明 |
|------|------|------|------|
| nickname | string | ❌ | |
| avatar | string | ❌ | URL |
| signature | string | ❌ | |

**成功响应**:

```json
{ "code": 0, "msg": "ok" }
```

---

### 1.5 搜索用户

```
GET /api/user/search?keyword={关键词}
Authorization: Bearer {token}
```

**参数**:

| 参数 | 类型 | 必填 | 说明 |
|------|------|------|------|
| keyword | string | ✅ | 按 username / nickname 模糊匹配，最多返回 20 条 |

**成功响应**:

```json
{
  "code": 0,
  "msg": "ok",
  "data": [
    { "id": 2, "username": "bob", "nickname": "Bob", "avatar": "", "signature": "" }
  ]
}
```

---

## 二、好友模块

### 2.1 发送好友申请

```
POST /api/friend/request?to_user_id={目标ID}&message={留言}
Authorization: Bearer {token}
```

**参数**:

| 参数 | 类型 | 必填 | 说明 |
|------|------|------|------|
| to_user_id | int | ✅ | 目标用户 ID |
| message | string | ❌ | 申请留言 |

**成功响应**:

```json
{ "code": 0, "msg": "ok", "data": { "request_id": 1 } }
```

**错误码**: `400` 不能添加自己 / 已是好友 / 申请已存在 / 申请次数太频繁

---

### 2.2 处理好友申请

```
POST /api/friend/handle?request_id={申请ID}&action={1|2}
Authorization: Bearer {token}
```

**参数**:

| 参数 | 类型 | 必填 | 说明 |
|------|------|------|------|
| request_id | int | ✅ | |
| action | int | ✅ | `1` 同意, `2` 拒绝 |
| approve | string | ❌ | 兼容旧参数: `"1"` 同意, `"0"` 拒绝 |

**成功响应**:

```json
{ "code": 0, "msg": "已同意" }   // 或 "已拒绝"
```

**错误码**: `400` 申请不存在 / 无权限（不是目标用户）/ 申请已处理

---

### 2.3 收到的待处理申请列表

```
GET /api/friend/requests
Authorization: Bearer {token}
```

**成功响应**:

```json
{
  "code": 0,
  "msg": "ok",
  "data": [
    {
      "id": 1,
      "from_user_id": 1,
      "to_user_id": 2,
      "message": "加个好友?",
      "status": 0,
      "created_at": 1796661780
    }
  ]
}
```

**status**: `0` 待处理, `1` 已同意, `2` 已拒绝

---

### 2.4 好友列表

```
GET /api/friend/list
Authorization: Bearer {token}
```

**成功响应**:

```json
{
  "code": 0,
  "msg": "ok",
  "data": [
    {
      "friend_id": 2,
      "username": "bob",
      "nickname": "Bob",
      "avatar": "",
      "remark": "",
      "online": false
    }
  ]
}
```

---

### 2.5 删除好友

```
DELETE /api/friend/remove?friend_id={好友ID}
Authorization: Bearer {token}
```

**成功响应**:

```json
{ "code": 0, "msg": "ok" }
```

---

### 2.6 设置好友备注

```
PUT /api/friend/remark?friend_id={好友ID}&remark={备注}
Authorization: Bearer {token}
```

**参数**:

| 参数 | 类型 | 必填 | 说明 |
|------|------|------|------|
| friend_id | int | ✅ | |
| remark | string | ✅ | 空串清空备注 |

**成功响应**:

```json
{ "code": 0, "msg": "ok" }
```

---

## 三、消息模块（HTTP 部分）

### 3.1 拉取聊天历史

```
GET /api/message/history?peer_id={对方ID}&page=1&page_size=30
Authorization: Bearer {token}
```

**参数**:

| 参数 | 类型 | 必填 | 默认 | 说明 |
|------|------|------|------|------|
| peer_id | int | ✅ | | 对方用户 ID |
| page | int | ❌ | 1 | |
| page_size | int | ❌ | 30 | |

**成功响应**:

```json
{
  "code": 0,
  "msg": "ok",
  "data": [
    {
      "id": 1,
      "from_user_id": 1,
      "to_user_id": 2,
      "content": "你好",
      "msg_type": "text",
      "extra": null,
      "created_at": 1796661790
    }
  ]
}
```

**副作用**: 调用后自动清除该 peer 的未读数（`markAsRead`）

---

## 四、文件模块

### 4.1 文件下载 ✅

```
GET /api/file/download?file_id={文件ID}
Authorization: Bearer {token}
```

**鉴权**: 只有会话双方（uploader_id 或 receiver_id）才能下载

**成功响应**: 二进制文件流，带 Header：

```
Content-Type: {自动识别, 默认 application/octet-stream}
Content-Disposition: attachment; filename="{原文件名}"
Content-Length: {大小}
```

**错误码**: `403` 无权限下载 / `404` 文件不存在

---

### 4.2 文件上传 ❌ 未实现

> **原因**: muduo HttpRequest 不解析 POST body，无法接收 multipart/form-data。
> **计划**: 后续走 WebSocket 二进制帧上传，或替换 HTTP 解析器后补上。
> **基础设施**: FileService::upload() 方法已写好，files 表已存在。

---

## 五、会话 & 未读模块

### 5.1 会话列表

```
GET /api/session/list
Authorization: Bearer {token}
```

**成功响应**:

```json
{
  "code": 0,
  "msg": "ok",
  "data": [
    {
      "peer_id": 2,
      "peer_username": "bob",
      "peer_nickname": "Bob",
      "peer_avatar": "",
      "last_msg_content": "你好",
      "last_msg_type": "text",
      "last_msg_id": 1,
      "last_msg_time": 1796661790,
      "unread_count": 2,
      "online": false
    }
  ]
}
```

**说明**: 按最后一条消息时间倒序，展示好友对话（非好友不展示）

---

### 5.2 未读数

```
GET /api/session/unread?peer_id={对方ID}    // 查指定会话
GET /api/session/unread                      // 查全局总数
Authorization: Bearer {token}
```

**成功响应**:

```json
{ "code": 0, "msg": "ok", "data": { "unread": 2 } }
```

---

## 六、WebSocket 协议

> **连接地址**: `ws://{host}:8081`
> **JWT 鉴权**: 连接后第一个消息必须是 `{"type":"auth", "token":"..."}`

### 6.1 消息格式

所有消息为 JSON 文本帧：

```json
{ "type": "...", "..." : "..." }
```

### 6.2 消息类型

| type | 方向 | 说明 |
|------|------|------|
| auth | 客户端→服务端 | 握手认证 |
| chat | 双向 | 文字消息 |
| ping | 双向 | 心跳探测 |
| auth_ok | 服务端→客户端 | 认证成功确认 |
| offline_msgs | 服务端→客户端 | 认证成功后推送离线消息 |
| error | 服务端→客户端 | 错误提示 |
| pong | 服务端→客户端 | 心跳响应 |

### 6.3 认证消息

```json
// 客户端 → 服务端
{ "type": "auth", "token": "eyJhbGciOiJIUzI1NiIs..." }

// 服务端 → 客户端（成功）
{ "type": "auth_ok", "user_id": 1 }

// 服务端 → 客户端（有离线消息时，先发这个再发 auth_ok）
{
  "type": "offline_msgs",
  "messages": [
    "{\"type\":\"chat\",...}",
    "{\"type\":\"chat\",...}"
  ]
}

// 服务端 → 客户端（失败，会立即断开）
{ "type": "error", "msg": "token invalid" }
```

### 6.4 发送文字消息

```json
// 客户端 → 服务端
{ "type": "chat", "to_user_id": 2, "content": "你好 bob!" }

// 服务端 → 发送者本人（回显 + 服务端分配的 msgId）
{
  "type": "chat",
  "message": {
    "id": 5,
    "from_user_id": 1,
    "to_user_id": 2,
    "content": "你好 bob!",
    "msg_type": "text",
    "created_at": 1796661790
  }
}

// 服务端 → 接收者（如果对方在线）
{ "type": "chat", "message": { ... } }

// 服务端 → 发送者本人（对方离线，消息已缓存为离线消息）
{ "type": "chat", "message": { ... } }   // 同样回显，无特殊标记
```

### 6.5 错误消息

```json
// 服务端返回
{ "type": "error", "msg": "非好友，不能发送消息" }
```

### 6.6 心跳

```json
// 客户端 → 服务端
{ "type": "ping" }

// 服务端 → 客户端
{ "type": "pong" }
```

### 6.7 连接生命周期

| 事件 | 行为 |
|------|------|
| TCP 连接建立 | 等待客户端 auth 消息 |
| auth 成功 | Redis 写入 `online:{userId}`，超时 90 秒 |
| auth 失败 | 返回 error 后立即断开 |
| TCP 断开 | Redis 删除 `online:{userId}` |
| 心跳超时（默认 90s 无活动）| 服务端主动关闭 |

---

## 七、未实现接口 & 计划

### ⚠️ HTTP POST body 问题

muduo HttpRequest 不解析 POST body，所以：
- **所有 HTTP 参数都放 URL query string**（包括 POST/PUT）
- **文件上传**走 HTTP 这条路行不通

### ❌ 文件上传（计划 WebSocket 二进制帧）

```
POST /api/file/upload     // 预留路由，handler 被注释掉了
```

**计划实现**:
- WebSocket 二进制帧发送文件分片（V1 简化：整文件一次性发送）
- 格式：`{type:"file_upload", filename:"report.pdf", size:12345, content_type:"application/pdf"}` + 二进制 body
- 服务端落盘 → 写 files 表 → WS 推给接收方 file 通知
- 接收方点下载走已实现的 `GET /api/file/download`

### ❌ WebSocket 文件通知消息类型

目前只有 `auth / chat / ping / auth_ok / offline_msgs / error / pong`，缺：
- `file_notify` — 接收方收到文件卡片
- `typing` — 输入状态（V1 不做）

### ❌ 其他 V1 排除项（按需求不做）

- 群聊、语音视频
- 消息撤回、已读回执
- 端到端加密
- 分片/断点续传
- 管理员后台、举报、敏感词过滤
- 消息转发、表情包

---

## 八、错误码汇总

| code | HTTP 语义 | 典型场景 |
|------|-----------|----------|
| 0 | 200 | 成功 |
| 400 | 400 | 参数缺漏 / 业务规则不满足（重复注册、非好友私聊等） |
| 401 | 401 | token 过期或缺失 |
| 403 | 403 | 有 token 但没权限（下载别人的文件等） |
| 404 | 404 | 用户不存在 / 文件不存在 |

---

## 九、完整接口清单

### HTTP（15 个，完成 14 个）

| Method | Path | 鉴权 | 状态 |
|--------|------|------|------|
| POST | `/api/user/register` | ❌ | ✅ |
| POST | `/api/user/login` | ❌ | ✅ |
| GET | `/api/user/me` | ✅ | ✅ |
| PUT | `/api/user/profile` | ✅ | ✅ |
| GET | `/api/user/search` | ✅ | ✅ |
| POST | `/api/friend/request` | ✅ | ✅ |
| POST | `/api/friend/handle` | ✅ | ✅ |
| GET | `/api/friend/requests` | ✅ | ✅ |
| GET | `/api/friend/list` | ✅ | ✅ |
| DELETE | `/api/friend/remove` | ✅ | ✅ |
| PUT | `/api/friend/remark` | ✅ | ✅ |
| GET | `/api/message/history` | ✅ | ✅ |
| ~~POST~~ | `/api/file/upload` | — | ❌ 注释掉了 |
| GET | `/api/file/download` | ✅ | ✅ |
| GET | `/api/session/list` | ✅ | ✅ |
| GET | `/api/session/unread` | ✅ | ✅ |

### WebSocket（3 种客户端消息类型，完成）

| type | 方向 | 状态 |
|------|------|------|
| auth | C→S | ✅ |
| chat | C↔S | ✅ |
| ping | C↔S | ✅ |

---

## 十、测试脚本

所有接口可用 curl 脚本一键回归：

```bash
cd ~/WebChat && bash scripts/test_api.sh
```

覆盖：注册 / 登录 / 个人信息 / 修改资料 / 搜索 / 好友申请 / 好友同意 / 好友拒绝 / 会话列表 / 未读数 / 安全校验 / 非法 token / 重复注册等 **15 个 case**。
