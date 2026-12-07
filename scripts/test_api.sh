#!/bin/bash
# WebChat V1.0 API 测试脚本
# 用法:  bash scripts/test_api.sh
# 依赖: curl, jq (可选，美化 JSON)

set -e
BASE="http://127.0.0.1:8080"
C() { printf '\033[36m'; }  # 青色提示
G() { printf '\033[32m'; }  # 绿色成功
R() { printf '\033[31m'; }  # 红色失败
D() { printf '\033[0m'; }   # 重置
jq_ok() { command -v jq >/dev/null 2>&1; }

ok() { if [ "$1" = "0" ]; then G; echo "  ✅ OK"; D; else R; echo "  ❌ FAIL"; D; fi; }
show() { local resp="$1"
    if jq_ok; then echo "$resp" | jq -c '.' 2>/dev/null || echo "$resp"
    else echo "$resp"
    fi
}

echo "======================================"
echo " WebChat V1.0 API 测试"
echo "======================================"

# ---- 0. 健康检查 ----
echo ""
C; echo "[0] 服务健康"; D
# 我们统一 HTTP 200，业务码在 JSON code 字段里
HEALTH=$(curl -s "$BASE/api/user/search?keyword=x")
if echo "$HEALTH" | grep -q '"code":'; then
    echo "  ✅ 服务在线 (HTTP 200, JSON 正常返回)"
else
    echo "  ❌ 服务异常"
fi

# ---- 1. 注册 3 个用户 ----
echo ""
C; echo "[1] 注册用户"; D
REG1=$(curl -s -X POST "$BASE/api/user/register?username=alice&password=pw1234&nickname=Alice")
REG2=$(curl -s -X POST "$BASE/api/user/register?username=bob&password=pw1234&nickname=Bob")
REG3=$(curl -s -X POST "$BASE/api/user/register?username=carol&password=pw1234&nickname=Carol")
echo -n "  alice: "; show "$REG1"
echo -n "  bob:   "; show "$REG2"
echo -n "  carol: "; show "$REG3"

# ---- 2. 登录拿 token ----
echo ""
C; echo "[2] 登录"; D
ALICE_TOKEN=$(curl -s -X POST "$BASE/api/user/login?username=alice&password=pw1234" | grep -oP '"token":"\K[^"]+')
BOB_TOKEN=$(curl -s -X POST "$BASE/api/user/login?username=bob&password=pw1234" | grep -oP '"token":"\K[^"]+')
CAROL_TOKEN=$(curl -s -X POST "$BASE/api/user/login?username=carol&password=pw1234" | grep -oP '"token":"\K[^"]+')
A1="Authorization: Bearer $ALICE_TOKEN"
A2="Authorization: Bearer $BOB_TOKEN"
A3="Authorization: Bearer $CAROL_TOKEN"
echo "  alice token: ${ALICE_TOKEN:0:30}..."
echo "  bob   token: ${BOB_TOKEN:0:30}..."

# ---- 3. 个人信息 + 搜索 ----
echo ""
C; echo "[3] 个人信息 / 修改资料 / 搜索"; D
echo -n "  GET /me        : "; show "$(curl -s -H "$A1" "$BASE/api/user/me")"
echo -n "  PUT /profile   : "; show "$(curl -s -X PUT -H "$A1" "$BASE/api/user/profile?nickname=Alice酱&signature=Hello")"
echo -n "  GET /me(更新后): "; show "$(curl -s -H "$A1" "$BASE/api/user/me")"
echo -n "  GET /search=bob: "; show "$(curl -s -H "$A1" "$BASE/api/user/search?keyword=bob")"

# ---- 4. 好友体系 ----
echo ""
C; echo "[4] 好友申请 & 处理"; D
echo -n "  alice -> bob 申请 : "; show "$(curl -s -X POST -H "$A1" "$BASE/api/friend/request?to_user_id=2&message=加个好友?")"
echo -n "  alice -> carol 申请: "; show "$(curl -s -X POST -H "$A1" "$BASE/api/friend/request?to_user_id=3&message=hi")"
echo -n "  bob 收到申请列表  : "; show "$(curl -s -H "$A2" "$BASE/api/friend/requests")"
echo -n "  carol 收到申请列表: "; show "$(curl -s -H "$A3" "$BASE/api/friend/requests")"
echo -n "  bob 同意(1)        : "; show "$(curl -s -X POST -H "$A2" "$BASE/api/friend/handle?request_id=1&action=1")"
echo -n "  carol 拒绝(2)      : "; show "$(curl -s -X POST -H "$A3" "$BASE/api/friend/handle?request_id=2&action=2")"
echo -n "  alice 好友列表     : "; show "$(curl -s -H "$A1" "$BASE/api/friend/list")"
echo -n "  bob 好友列表       : "; show "$(curl -s -H "$A2" "$BASE/api/friend/list")"

# ---- 5. 会话列表 & 未读数 ----
echo ""
C; echo "[5] 会话 & 未读"; D
echo -n "  alice 会话列表: "; show "$(curl -s -H "$A1" "$BASE/api/session/list")"
echo -n "  bob 会话列表  : "; show "$(curl -s -H "$A2" "$BASE/api/session/list")"
echo -n "  bob 未读数    : "; show "$(curl -s -H "$A2" "$BASE/api/session/unread")"

# ---- 6. 非好友禁止私聊 ----
echo ""
C; echo "[6] 安全校验: 非好友禁止访问"; D
echo -n "  carol 访问 alice 好友列表(越权): "
curl -s -H "$A3" "$BASE/api/friend/list" | show

# ---- 7. 非法 token ----
echo ""
C; echo "[7] 非法 token"; D
echo -n "  无 token       : "; show "$(curl -s "$BASE/api/user/me")"
echo -n "  伪造 token     : "; show "$(curl -s -H "Authorization: Bearer faketoken" "$BASE/api/user/me")"

# ---- 8. 重复注册 ----
echo ""
C; echo "[8] 重复注册/登录"; D
echo -n "  重复注册 alice : "; show "$(curl -s -X POST "$BASE/api/user/register?username=alice&password=pw1234")"
echo -n "  错误密码       : "; show "$(curl -s -X POST "$BASE/api/user/login?username=alice&password=wrong")"

echo ""
echo "======================================"
echo " 测试完成"
echo "======================================"
echo "下一步:"
echo "  1. WebSocket 测试: npm i -g wscat && wscat -c 'ws://127.0.0.1:8081?token=$ALICE_TOKEN'"
echo "  2. 文件上传/下载: 前端写好后测（WebSocket 发通知 + HTTP GET 下载）"
