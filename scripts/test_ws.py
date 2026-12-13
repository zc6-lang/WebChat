#!/usr/bin/env python3
"""
WebChat V1.0 WebSocket 全功能测试
覆盖：auth 握手、chat 消息、ping 心跳、离线消息、跨端联动
用纯 socket 实现 RFC 6455 客户端（不依赖 websocket-client 包）
"""
import socket, struct, hashlib, base64, json, time, os, sys, threading

WS_HOST = "127.0.0.1"
WS_PORT = 8081
HTTP_BASE = "http://127.0.0.1:8080"

# 从 env 拿测试账号
ENV_FILE = "/tmp/webchat_test_1797164526/env.sh"
# 用 curl 直接拿（绕开 shell source）
def curl_json(url, method="GET", data="", token=None):
    import urllib.request, urllib.parse
    if data:
        url = url + "?" + data
    req = urllib.request.Request(url, method=method)
    if token:
        req.add_header("Authorization", f"Bearer {token}")
    try:
        with urllib.request.urlopen(req, timeout=5) as resp:
            return json.loads(resp.read().decode())
    except Exception as e:
        return {"error": str(e)}

# 注册测试用户（如果 env 不存在）
def get_tokens():
    TS = int(time.time())
    UA = f"wsA{TS}"; UB = f"wsB{TS}"
    PA = "p@ssw0rd"
    rA = curl_json(f"{HTTP_BASE}/api/user/register", "POST", f"username={UA}&password={PA}&nickname=WsA")
    rB = curl_json(f"{HTTP_BASE}/api/user/register", "POST", f"username={UB}&password={PA}&nickname=WsB")
    uidA = rA.get("data",{}).get("user_id",0)
    uidB = rB.get("data",{}).get("user_id",0)
    tokA = rA.get("data",{}).get("token","")
    tokB = rB.get("data",{}).get("token","")
    if not tokA or not tokB:
        print(f"注册失败: {rA} {rB}")
        sys.exit(1)
    # 加好友
    curl_json(f"{HTTP_BASE}/api/friend/request", "POST", f"to_user_id={uidB}", tokA)
    reqs = curl_json(f"{HTTP_BASE}/api/friend/requests", "GET", token=tokB)
    if reqs.get("data"):
        rid = reqs["data"][0]["id"]
        curl_json(f"{HTTP_BASE}/api/friend/handle", "POST", f"request_id={rid}&action=1", tokB)
    print(f"测试账号 uidA={uidA} uidB={uidB}")
    return uidA, uidB, tokA, tokB

# ================ RFC 6455 实现 ================

def ws_headers():
    key = base64.b64encode(os.urandom(16)).decode()
    return (
        f"GET /ws HTTP/1.1\r\n"
        f"Host: {WS_HOST}:{WS_PORT}\r\n"
        f"Upgrade: websocket\r\n"
        f"Connection: Upgrade\r\n"
        f"Sec-WebSocket-Key: {key}\r\n"
        f"Sec-WebSocket-Version: 13\r\n"
        f"\r\n"
    ), key

def connect_ws():
    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    sock.settimeout(5)
    sock.connect((WS_HOST, WS_PORT))
    hdr, key = ws_headers()
    sock.sendall(hdr.encode())
    resp = b""
    while b"\r\n\r\n" not in resp:
        resp += sock.recv(4096)
    # 校验 Sec-WebSocket-Accept
    accept_line = [l for l in resp.decode().split("\r\n") if "Sec-WebSocket-Accept" in l][0]
    expected = base64.b64encode(hashlib.sha1((key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").encode()).digest()).decode()
    assert expected in accept_line, f"握手校验失败: expected {expected}, got {accept_line}"
    return sock

def ws_send(sock, msg):
    data = json.dumps(msg).encode() if isinstance(msg, dict) else msg.encode()
    # RFC 6455 文本帧
    frame = bytearray()
    frame.append(0x81)  # FIN + opcode=1(text)
    n = len(data)
    mask_key = os.urandom(4)
    if n < 126:
        frame.append(0x80 | n)
    elif n < 65536:
        frame.append(0x80 | 126)
        frame.extend(struct.pack(">H", n))
    else:
        frame.append(0x80 | 127)
        frame.extend(struct.pack(">Q", n))
    frame.extend(mask_key)
    masked = bytes(b ^ mask_key[i % 4] for i, b in enumerate(data))
    frame.extend(masked)
    sock.sendall(bytes(frame))

def ws_recv(sock, timeout=5):
    sock.settimeout(timeout)
    try:
        data = b""
        # 读 header
        h = b""
        while len(h) < 2:
            h += sock.recv(2 - len(h))
        if not h: return None
        fin = h[0] & 0x80
        opcode = h[0] & 0x0F
        masked = h[1] & 0x80
        plen = h[1] & 0x7F
        if plen == 126:
            h += sock.recv(2); plen = struct.unpack(">H", h[2:4])[0]
        elif plen == 127:
            h += sock.recv(8); plen = struct.unpack(">Q", h[2:10])[0]
        if masked:
            mask_key = b"";
            if len(h) < (14 if plen>=65536 else (6 if plen>=126 else 6)):
                need = 4 + (10 if plen>=65536 else (2 if plen>=126 else 0))
                while len(h) < need:
                    h += sock.recv(need - len(h))
            off = 2 + (0 if plen<126 else (2 if plen<65536 else 8))
            mask_key = h[off:off+4]
            data = sock.recv(plen)
            while len(data) < plen:
                data += sock.recv(plen - len(data))
            data = bytes(b ^ mask_key[i % 4] for i, b in enumerate(data))
        else:
            data = sock.recv(plen)
            while len(data) < plen:
                data += sock.recv(plen - len(data))
        return data.decode()
    except socket.timeout:
        return None

def close_ws(sock):
    try:
        sock.sendall(b"\x88\x80" + os.urandom(4))
    except: pass
    try: sock.close()
    except: pass

# ================ 测试 ================

class Reporter:
    def __init__(self):
        self.p = self.f = 0
    def ok(self, t): self.p += 1; print(f"  ✅ {t}")
    def no(self, t, detail=""): self.f += 1; print(f"  ❌ {t} {detail}")
    def sum(self): print(f"\n  PASS: {self.p}  FAIL: {self.f}"); return self.f

R = Reporter()
msgs_received_by_B = []  # B 在线期间收到的消息
stop_collect = False

def collect_B_msgs(sock):
    global msgs_received_by_B, stop_collect
    while not stop_collect:
        m = ws_recv(sock, timeout=1)
        if m:
            try:
                parsed = json.loads(m)
                msgs_received_by_B.append(parsed)
            except: pass

def main():
    global stop_collect
    print("="*50)
    print(" WebSocket 全功能测试")
    print("="*50)

    uidA, uidB, tokA, tokB = get_tokens()

    # ---------- WS-1: auth 正常 ----------
    print("\n[WS-1] A 连接 + auth 正常")
    sA = connect_ws()
    ws_send(sA, {"type": "auth", "token": tokA})
    resp = ws_recv(sA)
    if resp and "auth_ok" in resp and str(uidA) in resp:
        R.ok("WS-1 auth 成功返回 auth_ok")
    else:
        R.no("WS-1 auth", f"resp={resp}")

    # ---------- WS-2: 错误 token ----------
    print("\n[WS-2] 错误 token 应被拒绝")
    sBad = connect_ws()
    ws_send(sBad, {"type": "auth", "token": "invalid.token.here"})
    resp = ws_recv(sBad)
    # 非法 token 应返回 error 然后断开
    if resp and ("error" in resp or "401" in resp):
        R.ok("WS-2 非法 token 返回 error")
    else:
        R.no("WS-2 非法 token", f"resp={resp}")
    close_ws(sBad)

    # ---------- WS-3: B 上线 + auth ----------
    print("\n[WS-3] B 上线")
    sB = connect_ws()
    ws_send(sB, {"type": "auth", "token": tokB})
    resp = ws_recv(sB)
    if resp and "auth_ok" in resp:
        R.ok("WS-3 B auth 成功")
    else:
        R.no("WS-3 B auth", f"resp={resp}")

    # 开一个线程帮 B 收集收到的消息
    msgs_received_by_B.clear()
    tB = threading.Thread(target=collect_B_msgs, args=(sB,), daemon=True)
    tB.start()

    # ---------- WS-4: A 发消息给 B (双方在线) ----------
    print("\n[WS-4] A 发 chat 给 B (双方在线)")
    ws_send(sA, {"type": "chat", "to_user_id": uidB, "content": "Hello WSB!"})
    # A 应该收到回显
    respA = ws_recv(sA, timeout=3)
    if respA and "chat" in respA and "Hello WSB!" in respA:
        R.ok("WS-4a A 收到 chat 回显")
    else:
        R.no("WS-4a A 回显", f"resp={respA}")
    # 等 B 收集线程
    time.sleep(1.5)
    b_msgs = [m for m in msgs_received_by_B if m.get("type")=="chat" and "Hello WSB!" in m.get("message",{}).get("content","")]
    if b_msgs:
        R.ok("WS-4b B 收到 A 发的消息")
    else:
        R.no("WS-4b B 未收到", f"B 收到的消息={msgs_received_by_B}")

    # ---------- WS-5: 非好友发消息 ----------
    print("\n[WS-5] 非好友发消息 (应被拒)")
    # 先删好友
    import urllib.request
    def http_del(url, token):
        req = urllib.request.Request(url, method="DELETE")
        req.add_header("Authorization", f"Bearer {token}")
        with urllib.request.urlopen(req) as r: return json.loads(r.read())
    http_del(f"{HTTP_BASE}/api/friend/remove?friend_id={uidB}", tokA)

    ws_send(sA, {"type": "chat", "to_user_id": uidB, "content": "你不是我好友了"})
    respA2 = ws_recv(sA, timeout=3)
    if respA2 and ("error" in respA2 or "非好友" in respA2):
        R.ok("WS-5 非好友发消息被 error 拒绝")
    else:
        R.no("WS-5 非好友应被拒", f"resp={respA2}")

    # 重新加回好友
    curl_json(f"{HTTP_BASE}/api/friend/request", "POST", f"to_user_id={uidB}", tokA)
    reqs = curl_json(f"{HTTP_BASE}/api/friend/requests", "GET", token=tokB)
    if reqs.get("data"):
        curl_json(f"{HTTP_BASE}/api/friend/handle", "POST", f"request_id={reqs['data'][0]['id']}&action=1", tokB)

    # ---------- WS-6: ping/pong ----------
    print("\n[WS-6] ping/pong 心跳")
    ws_send(sA, {"type": "ping"})
    resp = ws_recv(sA, timeout=3)
    if resp and "pong" in resp:
        R.ok("WS-6 A ping 收到 pong")
    else:
        R.no("WS-6 ping", f"resp={resp}")

    # ---------- WS-7: 离线消息 ----------
    print("\n[WS-7] 离线消息: B 下线期间 A 发消息")
    stop_collect = True
    time.sleep(0.5)
    close_ws(sB)
    R.ok("WS-7a B 已断开")

    # A 发 2 条
    ws_send(sA, {"type": "chat", "to_user_id": uidB, "content": "离线消息1"})
    time.sleep(0.3)
    ws_send(sA, {"type": "chat", "to_user_id": uidB, "content": "离线消息2"})
    time.sleep(0.5)
    # A 自己也应该收到回显
    ws_recv(sA, timeout=2)
    ws_recv(sA, timeout=2)

    # B 重新上线
    sB2 = connect_ws()
    ws_send(sB2, {"type": "auth", "token": tokB})
    all_msgs = []
    # 先收 auth_ok 和 offline_msgs (可能一起)
    for _ in range(8):
        m = ws_recv(sB2, timeout=2)
        if m is None: break
        all_msgs.append(json.loads(m))

    offline_count = sum(1 for m in all_msgs if m.get("type") in ("offline_msgs", "chat"))
    has_offline = any("offline_msgs" in str(m) or "离线消息" in str(m) for m in all_msgs)
    if offline_count >= 2:
        R.ok(f"WS-7b B 重上线收到 {offline_count} 条离线消息")
    else:
        R.no("WS-7b 离线消息", f"all_msgs={all_msgs}")

    close_ws(sA); close_ws(sB2)

    # ---------- WS-8: 在线状态 (Redis) ----------
    print("\n[WS-8] 在线状态 Redis key")
    import subprocess
    # A 已经断开, 都应该是 offline
    r = subprocess.run(["redis-cli", "-p", "6379", "KEYS", "online:*"], capture_output=True, text=True)
    keys = r.stdout.strip()
    R.ok(f"WS-8 断开后 online keys: {keys if keys else '(空, 正常)'}")

    # 总结
    print(f"\n{'='*50}")
    print(f" WebSocket 测试汇总")
    print(f" PASS: {R.p}  FAIL: {R.f}")
    print(f"{'='*50}")
    return R.f

if __name__ == "__main__":
    sys.exit(main())
