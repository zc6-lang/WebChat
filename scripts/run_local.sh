#!/bin/bash
# WebChat V1.0 一键启动脚本（给你自己的终端用）
# 用法:  cd ~/WebChat && bash scripts/run_local.sh

set +e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
MYSQL_HOME="$ROOT/.mysql_data"   # 持久化到项目目录
CONF="$ROOT/config/webchat.conf"

echo "=========================================="
echo " WebChat V1.0 本地启动"
echo "=========================================="

# ---------- 1. MySQL ----------
echo ""
echo "[1/4] MySQL..."
MYSQL_SOCK="$MYSQL_HOME/run/mysqld.sock"
MYSQL_STARTED=0

if mysql -u root --socket="$MYSQL_SOCK" -e "SELECT 1" >/dev/null 2>&1; then
    echo "  已在运行 ✓"
else
    mkdir -p "$MYSQL_HOME"/{data,run,logs}
    if [ ! -f "$MYSQL_HOME/data/auto.cnf" ]; then
        echo "  初始化 datadir..."
        mysqld --initialize-insecure \
            --datadir="$MYSQL_HOME/data" \
            --log-error="$MYSQL_HOME/logs/init.log" 2>/dev/null
    fi
    echo "  启动独立 MySQL (port=3307)..."
    nohup mysqld \
        --datadir="$MYSQL_HOME/data" \
        --socket="$MYSQL_HOME/run/mysqld.sock" \
        --pid-file="$MYSQL_HOME/run/mysqld.pid" \
        --port=3307 \
        --bind-address=127.0.0.1 \
        --mysqlx=0 \
        --log-error="$MYSQL_HOME/logs/error.log" \
        > /dev/null 2>&1 &
    for i in {1..20}; do
        mysql -u root --socket="$MYSQL_SOCK" -e "SELECT 1" >/dev/null 2>&1 && break
        sleep 1
    done
    MYSQL_STARTED=1
fi

# 导入 schema
mysql -u root --socket="$MYSQL_SOCK" -e "USE webchat; SHOW TABLES;" 2>/dev/null | grep -q users || {
    echo "  导入 schema..."
    mysql -u root --socket="$MYSQL_SOCK" < "$ROOT/sql/schema.sql"
}
echo "  MySQL ready ✓"

# ---------- 2. Redis ----------
echo ""
echo "[2/4] Redis..."
if ! redis-cli ping 2>/dev/null | grep -q PONG; then
    redis-server --daemonize yes
fi
echo "  Redis ready ✓"

# ---------- 3. 配置 ----------
echo ""
echo "[3/4] 配置..."
sed -i 's/^mysql\.port =.*/mysql.port = 3307/' "$CONF"
sed -i 's/^mysql\.password =.*/mysql.password =/' "$CONF"
echo "  $CONF ✓"

# ---------- 4. WebChat ----------
echo ""
echo "[4/4] WebChat..."
if [ ! -f "$ROOT/build/webchat_server" ]; then
    bash "$ROOT/scripts/build.sh"
fi

# 杀旧的
pkill -f "webchat_server.*webchat.conf" 2>/dev/null
sleep 1

cd "$ROOT"
nohup ./build/webchat_server "$CONF" > /tmp/webchat.log 2>&1 &
SERVER_PID=$!

for i in {1..10}; do
    curl -s http://localhost:8080/api/health >/dev/null 2>&1 && break
    sleep 1
done

echo ""
echo "=========================================="
echo " ✅ 全部启动成功！"
echo "=========================================="
echo ""
echo " HTTP:  http://localhost:8080"
echo " WS:    ws://localhost:8081"
echo " 前端:  浏览器打开 webchat.html"
echo ""
echo " 进程:"
ps aux | grep -E "mysqld.*3307|webchat_server|redis-server" | grep -v grep | awk '{print "  PID="$2, $11}'
echo ""
echo "=========================================="
echo " HTTP health:"
curl -s http://localhost:8080/api/health
echo ""
echo "=========================================="
