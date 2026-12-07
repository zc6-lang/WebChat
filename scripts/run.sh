#!/bin/bash
# WebChat V1.0 一键安装 + 启动脚本
# 用法:  bash scripts/run.sh

ROOT="$(cd "$(dirname "$0")/.." && pwd)"

echo "======================================"
echo " WebChat V1.0 一键启动"
echo "======================================"

# ---- 1. 确认 MySQL / Redis 运行 ----
echo ""
echo "[1/5] 检查依赖服务..."
if ! sudo systemctl is-active mysql >/dev/null 2>&1; then
    echo "  MySQL 没运行，尝试启动..."
    sudo systemctl start mysql
    sleep 2
fi
if ! sudo systemctl is-active redis-server >/dev/null 2>&1; then
    echo "  Redis 没运行，尝试启动..."
    sudo systemctl start redis-server
    sleep 1
fi
echo "  MySQL:  $(sudo systemctl is-active mysql)"
echo "  Redis:  $(sudo systemctl is-active redis-server)"

# ---- 2. 清空 root 密码 ----
echo ""
echo "[2/5] 重置 MySQL root 密码为空..."
MYSQL_SOCK="/var/run/mysqld/mysqld.sock"

# 先试正常 root（可能已经空了）
if mysql -u root --socket="$MYSQL_SOCK" -e "SELECT 1" >/dev/null 2>&1; then
    echo "  root 已免密码 ✓"
else
    echo "  skip-grant-tables 重置..."
    sudo systemctl stop mysql
    # 等真正停干净
    for i in {1..10}; do
        if ! pgrep mysqld >/dev/null 2>&1; then break; fi
        sleep 1
    done

    # 用绝对路径起，并重定向所有输出
    sudo bash -c '/usr/bin/mysqld_safe --skip-grant-tables >/tmp/mysql_reset.log 2>&1 &'

    # 轮询等 socket 出来（最多 15 秒）
    READY=0
    for i in {1..15}; do
        if [ -e "$MYSQL_SOCK" ]; then
            sleep 1
            if mysql -u root --socket="$MYSQL_SOCK" -e "SELECT 1" >/dev/null 2>&1; then
                READY=1
                break
            fi
        fi
        sleep 1
    done

    if [ "$READY" -ne 1 ]; then
        echo "  ❌ skip-grant-tables 启动失败，日志："
        cat /tmp/mysql_reset.log | tail -20
        echo ""
        echo "  你可以手动跑："
        echo "    sudo systemctl start mysql"
        echo "    sudo cat /etc/mysql/debian.cnf   # 找 debian-sys-maint 密码"
        echo "    mysql -u debian-sys-maint -p   # 用它清 root 密码"
        exit 1
    fi

    mysql -u root --socket="$MYSQL_SOCK" <<'SQL'
FLUSH PRIVILEGES;
ALTER USER 'root'@'localhost' IDENTIFIED BY '';
FLUSH PRIVILEGES;
SQL

    # 停临时实例
    sudo pkill -f "mysqld_safe" 2>/dev/null || true
    sudo pkill -f "mysqld" 2>/dev/null || true
    sleep 2

    # 正常起
    sudo systemctl start mysql
    sleep 2
    echo "  root 密码已清空 ✓"
fi

# ---- 3. 导入 schema ----
echo ""
echo "[3/5] 初始化 webchat 数据库..."
mysql -u root --socket="$MYSQL_SOCK" < "$ROOT/sql/schema.sql" || {
    echo "  schema 导入失败，检查 MySQL 状态"
    exit 1
}
echo "  完成 ✓"

# ---- 4. 更新配置（密码空，端口默认） ----
echo ""
echo "[4/5] 确认 webchat.conf..."
CONF="$ROOT/config/webchat.conf"
sed -i 's/^mysql\.password =.*/mysql.password =/' "$CONF"
echo "  $CONF ✓"

# ---- 5. 构建 & 启动 ----
echo ""
echo "[5/5] 构建 + 启动 WebChat..."
cd "$ROOT"
if [ ! -f build/webchat_server ]; then
    bash scripts/build.sh
fi

echo ""
echo "======================================"
echo " 启动成功！HTTP:8080  WS:8081"
echo "Ctrl+C 退出"
echo "======================================"
exec "$ROOT/build/webchat_server" "$CONF"
