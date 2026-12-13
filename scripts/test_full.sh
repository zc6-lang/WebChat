#!/usr/bin/env bash
# WebChat V1.0 全功能测试脚本
# 覆盖 14 个 HTTP 接口 + 边界校验 + 跨端联动
set -u

BASE="http://127.0.0.1:8080"
PASS=0; FAIL=0
RED='\033[0;31m'; GREEN='\033[0;32m'; YELLOW='\033[1;33m'; NC='\033[0m'

# 测试报告目录
REPORT_DIR="/tmp/webchat_test_$(date +%s)"
mkdir -p "$REPORT_DIR"
LOG="$REPORT_DIR/report.txt"

pass() { echo -e "${GREEN}✅ PASS${NC} $1" | tee -a "$LOG"; PASS=$((PASS+1)); }
fail() { echo -e "${RED}❌ FAIL${NC} $1" | tee -a "$LOG"; FAIL=$((FAIL+1)); }
step() { echo -e "\n${YELLOW}━━━ $1 ━━━${NC}" | tee -a "$LOG"; }

# -------- 测试账号 --------
TS=$(date +%s)
UA="testerA${TS}"   # Alice 测试号
UB="testerB${TS}"   # Bob 测试号
PA="p@ssw0rd"
TOKEN_A=""; TOKEN_B=""
UID_A=0; UID_B=0

echo "============================================" | tee "$LOG"
echo " WebChat V1.0 全功能测试" | tee -a "$LOG"
echo " 开始时间: $(date '+%Y-%m-%d %H:%M:%S')" | tee -a "$LOG"
echo " HTTP Server: $BASE" | tee -a "$LOG"
echo "============================================" | tee -a "$LOG"

# =============================================
# 第一阶段：注册 / 登录
# =============================================
step "阶段一：注册 / 登录"

# 1.1 正常注册 A
echo -e "\n[1.1] 注册用户 A ($UA)"
R=$(curl -s -X POST "$BASE/api/user/register?username=$UA&password=$PA&nickname=TestA")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "0" ]; then
    UID_A=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['data']['user_id'])")
    TOKEN_A=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['data']['token'])")
    pass "1.1 注册成功 uid=$UID_A"
else
    fail "1.1 注册失败: $R"
fi

# 1.2 正常注册 B
echo -e "\n[1.2] 注册用户 B ($UB)"
R=$(curl -s -X POST "$BASE/api/user/register?username=$UB&password=$PA&nickname=TestB")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "0" ]; then
    UID_B=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['data']['user_id'])")
    TOKEN_B=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['data']['token'])")
    pass "1.2 注册成功 uid=$UID_B"
else
    fail "1.2 注册失败: $R"
fi

# 1.3 重复注册
echo -e "\n[1.3] 重复注册同一用户名"
R=$(curl -s -X POST "$BASE/api/user/register?username=$UA&password=$PA")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "400" ]; then
    pass "1.3 重复注册被拒 (code=400)"
else
    fail "1.3 重复注册应返回 400, 实际: $R"
fi

# 1.4 密码太短
echo -e "\n[1.4] 密码 < 6 字符"
R=$(curl -s -X POST "$BASE/api/user/register?username=shortpw${TS}&password=123")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "400" ]; then
    pass "1.4 密码太短被拒"
else
    fail "1.4 密码太短应返回 400, 实际: $R"
fi

# 1.5 空用户名
echo -e "\n[1.5] 空用户名"
R=$(curl -s -X POST "$BASE/api/user/register?username=&password=$PA")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "400" ]; then
    pass "1.5 空用户名被拒"
else
    fail "1.5 空用户名应返回 400, 实际: $R"
fi

# 1.6 正常登录
echo -e "\n[1.6] 正常登录"
R=$(curl -s -X POST "$BASE/api/user/login?username=$UA&password=$PA")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "0" ]; then
    UID_A_LOGIN=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['data']['user']['id'])")
    if [ "$UID_A" = "$UID_A_LOGIN" ]; then
        pass "1.6 登录成功 uid 匹配"
    else
        fail "1.6 登录 uid 不匹配: register=$UID_A login=$UID_A_LOGIN"
    fi
else
    fail "1.6 登录失败: $R"
fi

# 1.7 错误密码
echo -e "\n[1.7] 错误密码"
R=$(curl -s -X POST "$BASE/api/user/login?username=$UA&password=wrongpass")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "401" ]; then
    pass "1.7 错误密码返回 401"
else
    fail "1.7 错误密码应返回 401, 实际: $R"
fi

# 1.8 不存在的用户
echo -e "\n[1.8] 不存在的用户"
R=$(curl -s -X POST "$BASE/api/user/login?username=nobody_xxx_${TS}&password=$PA")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "401" ]; then
    pass "1.8 不存在用户返回 401"
else
    fail "1.8 不存在用户应返回 401, 实际: $R"
fi

# =============================================
# 第二阶段：个人信息 / 搜索
# =============================================
step "阶段二：个人信息 / 搜索"

# 2.1 拉取当前用户信息
echo -e "\n[2.1] GET /api/user/me (token A)"
R=$(curl -s "$BASE/api/user/me" -H "Authorization: Bearer $TOKEN_A")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "0" ]; then
    NAME=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['data']['nickname'])")
    if [ "$NAME" = "TestA" ]; then
        pass "2.1 me 接口返回正确昵称 TestA"
    else
        fail "2.1 me 昵称不对: $NAME"
    fi
else
    fail "2.1 me 失败: $R"
fi

# 2.2 无 token
echo -e "\n[2.2] me 无 token"
R=$(curl -s "$BASE/api/user/me")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "401" ]; then
    pass "2.2 无 token 返回 401"
else
    fail "2.2 应返回 401, 实际: $R"
fi

# 2.3 非法 token
echo -e "\n[2.3] 非法 token"
R=$(curl -s "$BASE/api/user/me" -H "Authorization: Bearer garbage.token.here")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "401" ]; then
    pass "2.3 非法 token 返回 401"
else
    fail "2.3 应返回 401, 实际: $R"
fi

# 2.4 修改资料
echo -e "\n[2.4] PUT /api/user/profile 修改昵称/签名"
R=$(curl -s -X PUT "$BASE/api/user/profile?nickname=新昵称TestA&signature=HelloWebChat&avatar=https://x.com/a.png" -H "Authorization: Bearer $TOKEN_A")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "0" ]; then
    # 再读一遍确认
    R2=$(curl -s "$BASE/api/user/me" -H "Authorization: Bearer $TOKEN_A")
    N2=$(echo $R2 | python3 -c "import sys,json;print(json.load(sys.stdin)['data']['nickname'])")
    S2=$(echo $R2 | python3 -c "import sys,json;print(json.load(sys.stdin)['data']['signature'])")
    if [ "$N2" = "新昵称TestA" ] && [ "$S2" = "HelloWebChat" ]; then
        pass "2.4 profile 修改并回读正确"
    else
        fail "2.4 回读不匹配 nickname=$N2 signature=$S2"
    fi
else
    fail "2.4 profile 修改失败: $R"
fi

# 2.5 搜索用户
echo -e "\n[2.5] 搜索 keyword=testerA"
R=$(curl -s "$BASE/api/user/search?keyword=testerA" -H "Authorization: Bearer $TOKEN_A")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
CNT=$(echo $R | python3 -c "import sys,json;print(len(json.load(sys.stdin)['data']))")
if [ "$CODE" = "0" ] && [ "$CNT" -ge 1 ]; then
    pass "2.5 搜索命中 $CNT 条"
else
    fail "2.5 搜索异常 code=$CODE count=$CNT: $R"
fi

# 2.6 搜索空结果
echo -e "\n[2.6] 搜索不存在关键词"
R=$(curl -s "$BASE/api/user/search?keyword=zzznonexistentxyz" -H "Authorization: Bearer $TOKEN_A")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
CNT=$(echo $R | python3 -c "import sys,json;print(len(json.load(sys.stdin)['data']))")
if [ "$CODE" = "0" ] && [ "$CNT" = "0" ]; then
    pass "2.6 空结果返回 []"
else
    fail "2.6 应返回空数组, 实际: $R"
fi

# =============================================
# 第三阶段：好友模块
# =============================================
step "阶段三：好友模块"

# 3.1 A 加 B 好友
echo -e "\n[3.1] A 发送好友申请 -> B"
R=$(curl -s -X POST "$BASE/api/friend/request?to_user_id=$UID_B&message=加个好友吧" -H "Authorization: Bearer $TOKEN_A")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "0" ]; then
    REQ_ID=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['data']['request_id'])")
    pass "3.1 好友申请已发送 req_id=$REQ_ID"
else
    fail "3.1 好友申请失败: $R"
    REQ_ID=0
fi

# 3.2 A 重复申请
echo -e "\n[3.2] A 重复申请同一个 B"
if [ "$REQ_ID" != "0" ]; then
    R=$(curl -s -X POST "$BASE/api/friend/request?to_user_id=$UID_B" -H "Authorization: Bearer $TOKEN_A")
    CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
    if [ "$CODE" = "400" ]; then
        pass "3.2 重复申请被拒 (400)"
    else
        fail "3.2 重复申请应返回 400, 实际: $R"
    fi
fi

# 3.3 加自己
echo -e "\n[3.3] A 申请加自己"
R=$(curl -s -X POST "$BASE/api/friend/request?to_user_id=$UID_A" -H "Authorization: Bearer $TOKEN_A")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "400" ]; then
    pass "3.3 加自己被拒"
else
    fail "3.3 加自己应返回 400, 实际: $R"
fi

# 3.4 B 查看待处理申请列表
echo -e "\n[3.4] B GET /api/friend/requests"
R=$(curl -s "$BASE/api/friend/requests" -H "Authorization: Bearer $TOKEN_B")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
CNT=$(echo $R | python3 -c "import sys,json;print(len(json.load(sys.stdin)['data']))")
if [ "$CODE" = "0" ] && [ "$CNT" -ge 1 ]; then
    # 确认 req_id 在列表里
    HAS=$(echo $R | python3 -c "import sys,json;d=json.load(sys.stdin)['data'];print(any(x['id']==$REQ_ID for x in d))")
    if [ "$HAS" = "True" ]; then
        pass "3.4 B 收到 A 的申请"
    else
        fail "3.4 申请列表里没找到 req_id=$REQ_ID"
    fi
else
    fail "3.4 B 未收到申请 code=$CODE count=$CNT: $R"
fi

# 3.5 B 同意申请
echo -e "\n[3.5] B 同意好友申请"
R=$(curl -s -X POST "$BASE/api/friend/handle?request_id=$REQ_ID&action=1" -H "Authorization: Bearer $TOKEN_B")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "0" ]; then
    pass "3.5 B 已同意"
else
    fail "3.5 同意失败: $R"
fi

# 3.6 再处理同一个申请
echo -e "\n[3.6] B 重复处理已处理过的申请"
R=$(curl -s -X POST "$BASE/api/friend/handle?request_id=$REQ_ID&action=1" -H "Authorization: Bearer $TOKEN_B")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "400" ]; then
    pass "3.6 重复处理被拒"
else
    fail "3.6 重复处理应返回 400, 实际: $R"
fi

# 3.7 A 好友列表
echo -e "\n[3.7] A 好友列表"
R=$(curl -s "$BASE/api/friend/list" -H "Authorization: Bearer $TOKEN_A")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
CNT=$(echo $R | python3 -c "import sys,json;print(len(json.load(sys.stdin)['data']))")
if [ "$CODE" = "0" ] && [ "$CNT" -ge 1 ]; then
    HAS=$(echo $R | python3 -c "import sys,json;d=json.load(sys.stdin)['data'];print(any(x['friend_id']==$UID_B for x in d))")
    if [ "$HAS" = "True" ]; then
        pass "3.7 A 的好友列表包含 B"
    else
        fail "3.7 A 好友列表里没 B"
    fi
else
    fail "3.7 A 好友列表异常: code=$CODE: $R"
fi

# 3.8 B 好友列表
echo -e "\n[3.8] B 好友列表"
R=$(curl -s "$BASE/api/friend/list" -H "Authorization: Bearer $TOKEN_B")
CNT=$(echo $R | python3 -c "import sys,json;print(len(json.load(sys.stdin)['data']))")
if [ "$CNT" -ge 1 ]; then
    pass "3.8 B 的好友列表也包含 A (count=$CNT)"
else
    fail "3.8 B 好友列表为空"
fi

# 3.9 设置备注
echo -e "\n[3.9] A 给 B 设置备注"
R=$(curl -s -X PUT "$BASE/api/friend/remark?friend_id=$UID_B&remark=我的好兄弟" -H "Authorization: Bearer $TOKEN_A")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "0" ]; then
    # 再查列表看备注
    R2=$(curl -s "$BASE/api/friend/list" -H "Authorization: Bearer $TOKEN_A")
    REMARK=$(echo $R2 | python3 -c "import sys,json;d=json.load(sys.stdin)['data'];b=[x for x in d if x['friend_id']==$UID_B][0];print(b['remark'])")
    if [ "$REMARK" = "我的好兄弟" ]; then
        pass "3.9 备注设置成功"
    else
        fail "3.9 备注不对: $REMARK"
    fi
else
    fail "3.9 设置备注失败: $R"
fi

# =============================================
# 第四阶段：消息历史 / 会话 / 未读 (此时还没发过消息，都是空)
# =============================================
step "阶段四：消息/会话/未读 (初始空状态)"

# 4.1 拉聊天历史
echo -e "\n[4.1] A 拉与 B 的聊天历史 (应空)"
R=$(curl -s "$BASE/api/message/history?peer_id=$UID_B&page=1&page_size=30" -H "Authorization: Bearer $TOKEN_A")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
CNT=$(echo $R | python3 -c "import sys,json;print(len(json.load(sys.stdin)['data']))")
if [ "$CODE" = "0" ] && [ "$CNT" = "0" ]; then
    pass "4.1 历史为空返回 []"
else
    fail "4.1 历史应为空, 实际 count=$CNT: $R"
fi

# 4.2 会话列表
echo -e "\n[4.2] A 会话列表 (应空，还没发消息)"
R=$(curl -s "$BASE/api/session/list" -H "Authorization: Bearer $TOKEN_A")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "0" ]; then
    pass "4.2 会话列表接口正常"
else
    fail "4.2 会话列表失败: $R"
fi

# 4.3 未读全局
echo -e "\n[4.3] A 全局未读数"
R=$(curl -s "$BASE/api/session/unread" -H "Authorization: Bearer $TOKEN_A")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
UNREAD=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['data']['unread'])")
if [ "$CODE" = "0" ] && [ "$UNREAD" = "0" ]; then
    pass "4.3 全局未读为 0"
else
    fail "4.3 未读异常 unread=$UNREAD: $R"
fi

# 4.4 未读指定 peer
echo -e "\n[4.4] A 指定 B 的未读数"
R=$(curl -s "$BASE/api/session/unread?peer_id=$UID_B" -H "Authorization: Bearer $TOKEN_A")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
UNREAD=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['data']['unread'])")
if [ "$CODE" = "0" ] && [ "$UNREAD" = "0" ]; then
    pass "4.4 指定 peer 未读为 0"
else
    fail "4.4 指定 peer 未读异常 unread=$UNREAD: $R"
fi

# =============================================
# 第五阶段：文件下载 (预期 404，还没文件)
# =============================================
step "阶段五：文件下载 (404 预期)"

echo -e "\n[5.1] 下载不存在的文件"
R=$(curl -s -o /dev/null -w "%{http_code}" "$BASE/api/file/download?file_id=99999" -H "Authorization: Bearer $TOKEN_A")
if [ "$R" = "404" ]; then
    pass "5.1 不存在文件返回 404"
else
    fail "5.1 应返回 HTTP 404, 实际 $R"
fi

# =============================================
# 第六阶段：清理 — 删除好友
# =============================================
step "阶段六：删除好友"

echo -e "\n[6.1] A 删除好友 B"
R=$(curl -s -X DELETE "$BASE/api/friend/remove?friend_id=$UID_B" -H "Authorization: Bearer $TOKEN_A")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "0" ]; then
    # 验证 B 的列表里也没 A
    R2=$(curl -s "$BASE/api/friend/list" -H "Authorization: Bearer $TOKEN_B")
    HAS=$(echo $R2 | python3 -c "import sys,json;d=json.load(sys.stdin)['data'];print(any(x['friend_id']==$UID_A for x in d))")
    if [ "$HAS" = "False" ]; then
        pass "6.1 删除后双向好友关系清除"
    else
        fail "6.1 B 的列表里还残留 A"
    fi
else
    fail "6.1 删除好友失败: $R"
fi

# 再申请一次，让 WS 测试能用
echo -e "\n[6.2] 重新加回好友 (为 WS 测试准备)"
R=$(curl -s -X POST "$BASE/api/friend/request?to_user_id=$UID_B" -H "Authorization: Bearer $TOKEN_A")
REQ_ID2=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['data']['request_id'])")
R=$(curl -s -X POST "$BASE/api/friend/handle?request_id=$REQ_ID2&action=1" -H "Authorization: Bearer $TOKEN_B")
CODE=$(echo $R | python3 -c "import sys,json;print(json.load(sys.stdin)['code'])")
if [ "$CODE" = "0" ]; then
    pass "6.2 已重新建立好友关系 uidA=$UID_A uidB=$UID_B"
else
    fail "6.2 重新加好友失败: $R"
fi

# =============================================
# 汇总
# =============================================
echo "" | tee -a "$LOG"
echo "============================================" | tee -a "$LOG"
echo " 阶段 1-6 (HTTP) 完成" | tee -a "$LOG"
echo " PASS: $PASS / FAIL: $FAIL" | tee -a "$LOG"
echo " 测试账号: UA=$UA(uid=$UID_A)  UB=$UB(uid=$UID_B)" | tee -a "$LOG"
echo " TOKEN_A=$TOKEN_A" | tee -a "$LOG"
echo " TOKEN_B=$TOKEN_B" | tee -a "$LOG"
echo " REPORT_DIR=$REPORT_DIR" | tee -a "$LOG"
echo "============================================" | tee -a "$LOG"

# 导出环境变量供 WS 测试
cat > "$REPORT_DIR/env.sh" <<EOF
export UID_A=$UID_A
export UID_B=$UID_B
export TOKEN_A='$TOKEN_A'
export TOKEN_B='$TOKEN_B'
export UA='$UA'
export UB='$UB'
export REPORT_DIR='$REPORT_DIR'
export PASS=$PASS FAIL=$FAIL
EOF

if [ "$FAIL" -gt 0 ]; then exit 1; fi
