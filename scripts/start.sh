#!/usr/bin/env bash
# ============================================================================
# WebChat V1.0 一键启动脚本
# 使用：bash scripts/start.sh
# 停服务：bash scripts/start.sh stop
# ============================================================================
set -u

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

MYSQL_PORT=3307
MYSQL_DATADIR="/tmp/wc_mysql2"             # /tmp 下 init 能成功（mount 权限允许）
MYSQL_SOCK="$MYSQL_DATADIR/run/mysqld.sock"
MYSQL_LOG="$MYSQL_DATADIR/logs/error.log"
MYSQL_USER=$(whoami)
MYSQL_BASEDIR=/usr

REDIS_PORT=6379
HTTP_PORT=8080
WS_PORT=8081
STATIC_PORT=8088

RED='\033[0;31m'; GREEN='\033[0;32m'; YELLOW='\033[1;33m'; NC='\033[0m'

log()  { echo -e "${GREEN}[>]${NC} $*"; }
warn() { echo -e "${YELLOW}[!]${NC} $*"; }
err()  { echo -e "${RED}[x]${NC} $*"; exit 1; }
wait_port() {
    local port=$1; local tries=0
    while ! ss -tln 2>/dev/null | grep -q ":$port "; do
        sleep 1; tries=$((tries+1))
        [ $tries -ge 15 ] && { err "端口 $port 15s 内未起来"; }
    done
    echo "ok"
}

# ---------------- stop ----------------
if [ "${1:-}" = "stop" ]; then
    log "清理残留进程..."
    pkill -9 -f "mysqld.*wc_mysql" 2>/dev/null
    pkill -9 -f "webchat_server config" 2>/dev/null
    pkill -9 -f "http.server $STATIC_PORT" 2>/dev/null
    sleep 1
    ss -tln 2>/dev/null | grep -E ":($HTTP_PORT|$WS_PORT|$MYSQL_PORT|$STATIC_PORT) " || log "端口全清"
    exit 0
fi

# ---------------- 0. 清理残留 ----------------
log "0/5 清理残留进程..."
pkill -9 -f "mysqld.*wc_mysql" 2>/dev/null
pkill -9 -f "webchat_server config" 2>/dev/null
pkill -9 -f "http.server $STATIC_PORT" 2>/dev/null
sleep 1

# ---------------- 1. Redis ----------------
log "1/5 Redis (port $REDIS_PORT)..."
if redis-cli -p $REDIS_PORT PING >/dev/null 2>&1; then
    log "Redis 已在运行"
else
    redis-server --port $REDIS_PORT --daemonize yes >/dev/null 2>&1
    wait_port $REDIS_PORT >/dev/null
    log "Redis 启动"
fi

# ---------------- 2. MySQL 独立实例 ----------------
log "2/5 MySQL 独立实例 (port $MYSQL_PORT)..."
if mysql -u root -h 127.0.0.1 -P $MYSQL_PORT -e "SELECT 1" >/dev/null 2>&1; then
    log "MySQL 已在运行"
else
    mkdir -p "$MYSQL_DATADIR"/{run,logs}
    if [ ! -d "$MYSQL_DATADIR/data/mysql" ]; then
        log "  首次初始化 data dir..."
        mysqld --initialize-insecure \
            --user="$MYSQL_USER" \
            --basedir="$MYSQL_BASEDIR" \
            --datadir="$MYSQL_DATADIR/data" \
            --log-error="$MYSQL_DATADIR/logs/init.err" || err "MySQL init 失败"
        log "  data dir 初始化完成"
    fi
    # exec 让 mysqld 成为该 shell 的 main 进程，防止被 sandbox 回收
    ( exec mysqld \
        --datadir="$MYSQL_DATADIR/data" \
        --socket="$MYSQL_SOCK" \
        --pid-file="$MYSQL_DATADIR/run/mysqld.pid" \
        --port=$MYSQL_PORT \
        --bind-address=127.0.0.1 \
        --mysqlx=0 \
        --log-error="$MYSQL_LOG" \
        --user="$MYSQL_USER" ) &
    wait_port $MYSQL_PORT >/dev/null
    log "MySQL 启动"
fi

# 确保 database + schema
mysql -u root -h 127.0.0.1 -P $MYSQL_PORT \
    -e "CREATE DATABASE IF NOT EXISTS webchat CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;" 2>/dev/null
if [ -f "sql/schema.sql" ]; then
    TABLES=$(mysql -u root -h 127.0.0.1 -P $MYSQL_PORT webchat -N -e "SHOW TABLES;" 2>/dev/null)
    if [ -z "$TABLES" ]; then
        log "  首次导入 schema..."
        mysql -u root -h 127.0.0.1 -P $MYSQL_PORT webchat < sql/schema.sql
        log "  schema 导入完成"
    else
        log "  schema 已存在 ($(echo "$TABLES" | wc -l) 张表)"
    fi
fi

# ---------------- 3. 编译 ----------------
log "3/5 编译 webchat_server..."
mkdir -p build
cd build
if [ ! -f CMakeCache.txt ]; then
    cmake .. -DCMAKE_BUILD_TYPE=Release 2>&1 | tail -3 || err "cmake 失败"
fi
make -j$(nproc) 2>&1 | tail -3 || err "make 失败"
cd "$ROOT"
log "编译完成"

# ---------------- 4. WebChat 后端 ----------------
log "4/5 WebChat 后端 (HTTP $HTTP_PORT + WS $WS_PORT)..."
# 再次 exec，防止 sandbox 回收
( exec ./build/webchat_server config/webchat.conf ) &
wait_port $HTTP_PORT >/dev/null
wait_port $WS_PORT >/dev/null
log "WebChat 后端启动"

# ---------------- 5. 前端静态服务 ----------------
log "5/5 前端静态 (port $STATIC_PORT)..."
( exec python3 -m http.server $STATIC_PORT --bind 0.0.0.0 ) &
wait_port $STATIC_PORT >/dev/null
log "前端静态启动"

# ---------------- Done ----------------
echo ""
echo "==============================================="
echo -e " ${GREEN}🎉 全部服务就绪${NC}"
echo "==============================================="
echo -e "  Redis       ${YELLOW}localhost:$REDIS_PORT${NC}      (系统服务)"
echo -e "  MySQL       ${YELLOW}localhost:$MYSQL_PORT${NC}      (独立实例, datadir=$MYSQL_DATADIR)"
echo -e "  WebChat API ${YELLOW}http://localhost:$HTTP_PORT${NC}"
echo -e "  WebChat WS  ${YELLOW}ws://localhost:$WS_PORT/ws${NC}"
echo -e "  前端页面    ${YELLOW}http://localhost:$STATIC_PORT/webchat.html${NC}"
echo ""
echo "  停服务: bash scripts/start.sh stop"
echo "==============================================="
