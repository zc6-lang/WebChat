// scripts/gen_doc.js — 生成 WebChat 项目交付 Word 文档
const fs = require('fs');
const path = require('path');
const {
  Document, Packer, Paragraph, TextRun, Table, TableRow, TableCell,
  AlignmentType, HeadingLevel, BorderStyle, WidthType, ShadingType,
  PageNumber, Header, Footer,
} = require('docx');

// ===== 字体：Windows 用 Microsoft YaHei =====
const FONT = { ascii: "Microsoft YaHei", hAnsi: "Microsoft YaHei", eastAsia: "Microsoft YaHei" };

// ===== 通用样式 =====
function h1(text) {
  return new Paragraph({ heading: HeadingLevel.HEADING_1, spacing: { before: 320, after: 200 },
    children: [new TextRun({ text, font: FONT, size: 36, bold: true })] });
}
function h2(text) {
  return new Paragraph({ heading: HeadingLevel.HEADING_2, spacing: { before: 240, after: 120 },
    children: [new TextRun({ text, font: FONT, size: 28, bold: true })] });
}
function h3(text) {
  return new Paragraph({ heading: HeadingLevel.HEADING_3, spacing: { before: 180, after: 80 },
    children: [new TextRun({ text, font: FONT, size: 24, bold: true })] });
}
function p(text, opts={}) {
  return new Paragraph({ spacing: { after: 80, line: 360 }, ...opts,
    children: [new TextRun({ text, font: FONT, size: 22 })] });
}
function code(text) {
  return new Paragraph({ spacing: { after: 60, before: 60 }, indent: { left: 400 },
    shading: { type: ShadingType.CLEAR, fill: "F3F4F6" },
    children: [new TextRun({ text, font: { ascii: "Consolas", hAnsi: "Consolas", eastAsia: "Microsoft YaHei" }, size: 20 })] });
}
function bullet(text) {
  return new Paragraph({ spacing: { after: 40 }, indent: { left: 400, hanging: 240 },
    children: [
      new TextRun({ text: "\u2022 ", font: FONT, size: 22 }),
      new TextRun({ text, font: FONT, size: 22 }),
    ] });
}

// ===== 表格辅助 =====
const border = { style: BorderStyle.SINGLE, size: 1, color: "CCCCCC" };
const borders = { top: border, bottom: border, left: border, right: border };
function cell(text, opts={}) {
  const isHeader = !!opts.header;
  return new TableCell({
    borders, width: opts.width || { size: 2000, type: WidthType.DXA },
    shading: isHeader ? { fill: "4F46E5", type: ShadingType.CLEAR } : undefined,
    margins: { top: 60, bottom: 60, left: 100, right: 100 },
    children: [new Paragraph({ children: [new TextRun({ text, font: FONT, size: 20, color: isHeader ? "FFFFFF" : "000000", bold: isHeader })] })]
  });
}

// ===== 1. 封面 =====
const coverSection = [{
  properties: {
    page: { size: { width: 11906, height: 16838 }, margin: { top: 1440, right: 1440, bottom: 1440, left: 1440 } }
  },
  children: [
    new Paragraph({ spacing: { before: 2400 }, alignment: AlignmentType.CENTER,
      children: [new TextRun({ text: "WebChat V1.0", font: FONT, size: 72, bold: true, color: "4F46E5" })] }),
    new Paragraph({ spacing: { before: 200 }, alignment: AlignmentType.CENTER,
      children: [new TextRun({ text: "基于 Muduo 的一对一网页私聊系统", font: FONT, size: 36, color: "6B7280" })] }),
    new Paragraph({ spacing: { before: 800 }, alignment: AlignmentType.CENTER,
      children: [new TextRun({ text: "项目交付文档", font: FONT, size: 32, color: "374151" })] }),
    new Paragraph({ spacing: { before: 200 }, alignment: AlignmentType.CENTER,
      children: [new TextRun({ text: "后端 + 前端", font: FONT, size: 28, color: "6B7280" })] }),
    new Paragraph({ spacing: { before: 1200 }, alignment: AlignmentType.CENTER,
      children: [new TextRun({ text: "2026 年 12 月 11 日", font: FONT, size: 24, color: "9CA3AF" })] }),
  ]
}];

// ===== 2. 正文 =====
const bodySection = [{
  properties: {
    page: { size: { width: 11906, height: 16838 }, margin: { top: 1440, right: 1440, bottom: 1440, left: 1440 } }
  },
  headers: { default: new Header({ children: [
    new Paragraph({ alignment: AlignmentType.RIGHT, children: [new TextRun({ text: "WebChat V1.0 — 项目交付文档", font: FONT, size: 18, color: "9CA3AF" })] })
  ]}) },
  footers: { default: new Footer({ children: [
    new Paragraph({ alignment: AlignmentType.CENTER, children: [
      new TextRun({ text: "第 ", font: FONT, size: 18, color: "9CA3AF" }),
      new TextRun({ children: [PageNumber.CURRENT], font: FONT, size: 18, color: "9CA3AF" }),
      new TextRun({ text: " 页", font: FONT, size: 18, color: "9CA3AF" }),
    ] })
  ]}) },
  children: [

    // ---- 项目概述 ----
    h1("一、项目概述"),
    p("WebChat V1.0 是一个基于 C++ 网络库 Muduo 实现的一对一网页聊天系统，包含完整的后端服务和前端单页应用。后端提供 HTTP + WebSocket 双协议接口，前端以单文件 HTML + Tailwind CSS 的轻量形式对接。"),

    h2("技术栈一览"),
    new Table({ width: { size: 100, type: WidthType.PERCENTAGE }, columnWidths: [2400, 2400, 4226],
      rows: [
        new TableRow({ children: [cell("模块", {header:true}), cell("技术", {header:true}), cell("说明", {header:true})] }),
        new TableRow({ cantSplit: true, children: [cell("后端语言"), cell("C++17"), cell("34 个源文件，约 4000 行")] }),
        new TableRow({ cantSplit: true, children: [cell("网络框架"), cell("Muduo"), cell("非阻塞 TCP + HTTP + WebSocket")] }),
        new TableRow({ cantSplit: true, children: [cell("构建工具"), cell("CMake 3.16+"), cell("GCC 7+")] }),
        new TableRow({ cantSplit: true, children: [cell("数据库"), cell("MySQL 8.4 / 5.7+"), cell("线程安全连接池，utf8mb4")] }),
        new TableRow({ cantSplit: true, children: [cell("缓存"), cell("Redis"), cell("在线状态、离线消息、未读数")] }),
        new TableRow({ cantSplit: true, children: [cell("鉴权"), cell("JWT HS256"), cell("7 天有效期，header Bearer token")] }),
        new TableRow({ cantSplit: true, children: [cell("前端"), cell("HTML + Tailwind CDN + 原生 JS"), cell("单文件 SPA，零构建")] }),
        new TableRow({ cantSplit: true, children: [cell("加密"), cell("OpenSSL 3.x"), cell("SHA256 + salt + 10000 轮迭代")] }),
      ] }),

    // ---- 项目结构 ----
    h1("二、项目目录结构"),
    code("WebChat/"),
    code("\u251C\u2500\u2500 CMakeLists.txt              # C++ 构建入口"),
    code("\u251C\u2500\u2500 README.md                   # 项目说明"),
    code("\u251C\u2500\u2500 webchat.html                # \u2B50 前端单页（本次新增）"),
    code("\u251C\u2500\u2500 config/webchat.conf        # 运行时配置"),
    code("\u251C\u2500\u2500 docs/api.md                 # 接口文档"),
    code("\u251C\u2500\u2500 sql/schema.sql              # MySQL 建表脚本"),
    code("\u251C\u2500\u2500 scripts/                    # 启动/编译/测试脚本"),
    code("\u2514\u2500\u2500 src/                        # C++ 后端源码"),
    code("    \u251C\u2500\u2500 main.cpp                   # 程序入口"),
    code("    \u251C\u2500\u2500 App.cpp / App.h           # 应用主控"),
    code("    \u251C\u2500\u2500 cache/RedisClient         # hiredis 封装"),
    code("    \u251C\u2500\u2500 common/Config/Logger     # 配置 + 日志"),
    code("    \u251C\u2500\u2500 db/MySQLPool              # 连接池"),
    code("    \u251C\u2500\u2500 http/                      # HTTP 服务 + 路由 handlers"),
    code("    \u251C\u2500\u2500 service/                  # 业务层（5 个 Service）"),
    code("    \u251C\u2500\u2500 util/                      # Crypto / JwtAuth / Utils"),
    code("    \u2514\u2500\u2500 ws/WebSocketServer         # RFC 6455 自实现"),

    // ---- 后端功能 ----
    h1("三、后端功能说明"),
    p("后端已实现完整的一对一私聊业务，接口文档见 docs/api.md。以下为核心模块："),

    h2("用户模块"),
    new Table({ width: { size: 100, type: WidthType.PERCENTAGE }, columnWidths: [1400, 1600, 6026],
      rows: [
        new TableRow({ children: [cell("接口", {header:true}), cell("方法", {header:true}), cell("说明", {header:true})] }),
        new TableRow({ children: [cell("/api/user/register"), cell("POST"), cell("注册新用户，返回 token + user_id")] }),
        new TableRow({ children: [cell("/api/user/login"), cell("POST"), cell("登录校验，返回 token + user 资料")] }),
        new TableRow({ children: [cell("/api/user/me"), cell("GET"), cell("拉取当前用户信息（需鉴权）")] }),
        new TableRow({ children: [cell("/api/user/profile"), cell("PUT"), cell("修改昵称/头像/签名")] }),
        new TableRow({ children: [cell("/api/user/search"), cell("GET"), cell("按用户名/昵称模糊搜索，最多 20 条")] }),
      ] }),

    h2("好友模块"),
    new Table({ width: { size: 100, type: WidthType.PERCENTAGE }, columnWidths: [1400, 1600, 6026],
      rows: [
        new TableRow({ children: [cell("接口", {header:true}), cell("方法", {header:true}), cell("说明", {header:true})] }),
        new TableRow({ children: [cell("/api/friend/request"), cell("POST"), cell("发送好友申请")] }),
        new TableRow({ children: [cell("/api/friend/handle"), cell("POST"), cell("同意或拒绝申请")] }),
        new TableRow({ children: [cell("/api/friend/requests"), cell("GET"), cell("待处理申请列表")] }),
        new TableRow({ children: [cell("/api/friend/list"), cell("GET"), cell("好友列表（含在线状态）")] }),
        new TableRow({ children: [cell("/api/friend/remove"), cell("DELETE"), cell("删除好友")] }),
        new TableRow({ children: [cell("/api/friend/remark"), cell("PUT"), cell("设置好友备注")] }),
      ] }),

    h2("消息 / 会话 / 文件"),
    new Table({ width: { size: 100, type: WidthType.PERCENTAGE }, columnWidths: [1400, 1600, 6026],
      rows: [
        new TableRow({ children: [cell("接口", {header:true}), cell("方法", {header:true}), cell("说明", {header:true})] }),
        new TableRow({ children: [cell("/api/message/history"), cell("GET"), cell("分页拉取聊天历史，自动清未读")] }),
        new TableRow({ children: [cell("/api/session/list"), cell("GET"), cell("会话列表 + 最后消息预览 + 未读数")] }),
        new TableRow({ children: [cell("/api/session/unread"), cell("GET"), cell("指定会话未读数或全局总数")] }),
        new TableRow({ children: [cell("/api/file/download"), cell("GET"), cell("鉴权下载（仅双方可下）")] }),
      ] }),

    h2("WebSocket 实时通信"),
    p("连接地址：ws://host:8081/ws，JWT 鉴权后可实时收发消息："),
    new Table({ width: { size: 100, type: WidthType.PERCENTAGE }, columnWidths: [1800, 1400, 5826],
      rows: [
        new TableRow({ children: [cell("消息类型", {header:true}), cell("方向", {header:true}), cell("说明", {header:true})] }),
        new TableRow({ children: [cell("auth"), cell("C \u2192 S"), cell("握手鉴权，携带 JWT")] }),
        new TableRow({ children: [cell("auth_ok"), cell("S \u2192 C"), cell("鉴权成功，返回 user_id")] }),
        new TableRow({ children: [cell("offline_msgs"), cell("S \u2192 C"), cell("登录后补发离线缓存消息")] }),
        new TableRow({ children: [cell("chat"), cell("双向"), cell("文字消息（回显 + 推送对方）")] }),
        new TableRow({ children: [cell("ping / pong"), cell("双向"), cell("30 秒心跳，90 秒超时断开")] }),
        new TableRow({ children: [cell("error"), cell("S \u2192 C"), cell("通用错误提示")] }),
      ] }),

    // ---- 前端功能 ----
    h1("四、前端功能说明"),
    p("前端为单文件 HTML（webchat.html），使用 Tailwind CSS CDN，无需构建工具。对接后端所有 HTTP 接口和 WebSocket 协议。"),

    h2("界面构成"),
    new Table({ width: { size: 100, type: WidthType.PERCENTAGE }, columnWidths: [2000, 7026],
      rows: [
        new TableRow({ children: [cell("区域", {header:true}), cell("功能", {header:true})] }),
        new TableRow({ children: [cell("登录 / 注册页"), cell("Tab 切换，用户名+密码表单，自动登录跳转")] }),
        new TableRow({ children: [cell("左侧：会话列表"), cell("按最后消息时间倒序，未读红点，最后消息预览")] }),
        new TableRow({ children: [cell("左侧：好友管理弹窗"), cell("待处理申请（同意/拒绝）、好友列表、删除")] }),
        new TableRow({ children: [cell("左侧：搜索弹窗"), cell("按关键词模糊搜索用户 → 发送好友申请")] }),
        new TableRow({ children: [cell("中间：聊天窗口"), cell("消息气泡（自己右绿、对方左灰），Enter 发送")] }),
        new TableRow({ children: [cell("底部：WS 状态指示灯"), cell("绿色=在线，红色=未连接，断线自动重连")] }),
      ] }),

    h2("前端对接的后端接口"),
    new Table({ width: { size: 100, type: WidthType.PERCENTAGE }, columnWidths: [1600, 1800, 5626],
      rows: [
        new TableRow({ children: [cell("模块", {header:true}), cell("对接方式", {header:true}), cell("接口 / 类型", {header:true})] }),
        new TableRow({ children: [cell("用户"), cell("HTTP"), cell("register / login / me / search")] }),
        new TableRow({ children: [cell("好友"), cell("HTTP"), cell("list / requests / request / handle / remove")] }),
        new TableRow({ children: [cell("会话"), cell("HTTP"), cell("list / unread")] }),
        new TableRow({ children: [cell("消息"), cell("HTTP"), cell("history（分页拉历史）")] }),
        new TableRow({ children: [cell("实时聊天"), cell("WebSocket"), cell("auth / chat / ping / pong / offline_msgs")] }),
      ] }),

    h2("前端亮点"),
    bullet("零构建：单文件 HTML + Tailwind CDN，双击即可打开"),
    bullet("自动重连：WebSocket 断线 3 秒后自动重连并重新 auth"),
    bullet("30 秒心跳：ping / pong 维持连接活跃，服务端 90 秒超时断开"),
    bullet("网络异常友好捕获：fetch try/catch，失败 toast 提示，不崩溃"),
    bullet("乐观消息回显：发送消息先本地渲染，提升即时体验"),
    bullet("未读红点自动刷新：每次收/发消息后自动刷新会话列表"),

    // ---- 如何运行 ----
    h1("五、如何运行"),

    h2("后端（C++）"),
    p("后端需要 Linux（推荐 Ubuntu 22.04 / WSL2）环境，依赖：muduo 源码 + MySQL 5.7+ + Redis + OpenSSL 3.x + zstd + hiredis。"),
    code("# 1. 克隆项目\ncd WebChat\n\n# 2. 切阿里 apt 源（推荐）\nsed -i 's|http://archive.ubuntu.com|http://mirrors.aliyun.com|g' /etc/apt/sources.list\napt-get update -y\n\n# 3. 安装依赖\napt-get install -y build-essential cmake git pkg-config \\\n  libssl-dev zlib1g-dev libzstd-dev libmysqlclient-dev libhiredis-dev \\\n  libboost-all-dev libprotobuf-dev protobuf-compiler mysql-server redis-server\n\n# 4. 编译 muduo（假设放在 /home/luobin/muduo）\ncd /home/luobin/muduo && mkdir build && cd build\ncmake .. -DCMAKE_BUILD_TYPE=Release && make -j$(nproc)\n\n# 5. 一键编译 + 启动（脚本会自动起 MySQL/Redis、重置 root 密码、导入 schema）\ncd ~/WebChat\nbash scripts/run.sh\n\n# 编译产物: build/webchat_server\n# 默认端口: HTTP 8080, WebSocket 8081"),

    h2("前端"),
    p("前端无需编译，任何静态服务器都能跑。后端地址在 webchat.html 顶部 CONFIG 中配置："),
    code("const CONFIG = {\n  HTTP_BASE:  'http://localhost:8080',   // 后端 HTTP\n  WS_URL:     'ws://localhost:8081/ws',  // 后端 WebSocket\n};"),

    p("三种方式预览："),
    bullet("方式 A：直接双击 webchat.html（注意：file:// 可能有 CORS 限制）"),
    bullet("方式 B：本地起 Node 静态服务器"),
    bullet("方式 C：VSCode Live Server 插件"),

    code("# Node 静态服务器示例（在 WebChat 目录下）\nnode -e \"const http=require('http'),fs=require('fs'),path=require('path');http.createServer((req,res)=>{let f=req.url==='/'?'/webchat.html':req.url;fs.readFile('.'+f,(e,d)=>{if(e){res.writeHead(404);res.end('Not found');return}res.writeHead(200,{'Content-Type':'text/html;charset=utf-8'});res.end(d)})}).listen(3000,'127.0.0.1',()=>console.log('OK http://127.0.0.1:3000'))\""),

    // ---- 测试覆盖 ----
    h1("六、测试覆盖"),

    h2("浏览器实测（已通过）"),
    new Table({ width: { size: 100, type: WidthType.PERCENTAGE }, columnWidths: [3000, 6026],
      rows: [
        new TableRow({ children: [cell("测试项", {header:true}), cell("结果", {header:true})] }),
        new TableRow({ children: [cell("登录页渲染（渐变背景 + W logo）"), cell("通过")] }),
        new TableRow({ children: [cell("注册 Tab 切换（双向）"), cell("通过")] }),
        new TableRow({ children: [cell("后端挂了时错误 toast 提示"), cell("通过（修复后）")] }),
        new TableRow({ children: [cell("console 零 error"), cell("通过（仅 Tailwind CDN warn）")] }),
        new TableRow({ children: [cell("页面不崩溃 / 不跳转"), cell("通过")] }),
      ] }),

    h2("curl 回归测试（后端跑起来后）"),
    p("scripts/test_api.sh 覆盖 15 个 case：注册 / 登录 / 资料 / 搜索 / 好友申请 / 同意 / 拒绝 / 会话 / 未读 / 安全校验 / 非法 token / 重复注册 等。"),

    h2("已知未覆盖项（待后端联调）"),
    bullet("完整功能闭环：注册 → 登录 → 加好友 → 发送消息 → 接收消息"),
    bullet("WebSocket 完整链路：auth → chat → 回显 → 心跳 → 断线重连"),
    bullet("offline_msgs 离线消息补推（前端已留 case 但未实现具体推送）"),
    bullet("聊天乐观回显是否重复（sendChat 手动 push + 后端 chat 回显）"),

    // ---- Git 信息 ----
    h1("七、代码交付信息"),
    new Table({ width: { size: 100, type: WidthType.PERCENTAGE }, columnWidths: [2400, 6626],
      rows: [
        new TableRow({ children: [cell("项目", {header:true}), cell("值", {header:true})] }),
        new TableRow({ children: [cell("仓库地址"), cell("https://github.com/zc6-lang/WebChat.git")] }),
        new TableRow({ children: [cell("分支"), cell("master")] }),
        new TableRow({ children: [cell("最新 commit"), cell("62ea9e6 — feat: add WebChat frontend SPA")] }),
        new TableRow({ children: [cell("commit 内容"), cell("新增 webchat.html（801 行），含登录/注册/会话/好友/搜索/聊天 + WebSocket + 错误提示修复")] }),
        new TableRow({ children: [cell("本地预览"), cell("http://127.0.0.1:3000")] }),
        new TableRow({ children: [cell("后端默认端口"), cell("HTTP 8080, WebSocket 8081")] }),
      ] }),

    new Paragraph({ spacing: { before: 600 }, alignment: AlignmentType.CENTER,
      children: [new TextRun({ text: "— 文档结束 —", font: FONT, size: 20, color: "9CA3AF" })] }),
  ]
}];

// ===== 生成文档 =====
const doc = new Document({ sections: [...coverSection, ...bodySection] });
const outPath = path.join(__dirname, '..', 'WebChat-项目交付文档.docx');

Packer.toBuffer(doc).then(buffer => {
  fs.writeFileSync(outPath, buffer);
  console.log("OK -> " + path.resolve(outPath));
  console.log("Size: " + buffer.length + " bytes");
});
