#!/bin/bash
# WebChat V1.0 一键安装 + 启动脚本
# 用法:  bash scripts/run.sh

set -e

ROOT="$(cd "$(dirname "$0")/.." && pwd)"

echo "======================================"
echo " WebChat V1.0 一键启动"
echo "======================================"

# ---- 1. 确认 MySQL / Redis 运行 ----
echo ""
echo "[1/5] 检查依赖服务..."
sudo systemctl is-active mysql >/dev/null 2>&1 || {
    echo "  MySQL 没运行，尝试启动..."
    sudo systemctl start mysql
}
sudo systemctl is-active redis-server >/dev/null 2>&1 || {
    echo "  Redis 没运行，尝试启动..."
    sudo systemctl start redis-server
}

# ---- 2. 清空 root 密码 ----
echo ""
echo "[2/5] 重置 MySQL root 密码为空..."
# 先试正常 root（可能已经空了）
if mysql -u root -e "SELECT 1" >/dev/null 2>&1; then
    echo "  root 已免密码 ✓"
else
    echo "  skip-grant-tables 重置..."
    sudo systemctl stop mysql
    sleep 1
    sudo mysqld_safe --skip-grant-tables &>/tmp/mysql_reset.log &
    sleep 3
    mysql -u root <<'SQL'
FLUSH PRIVILEGES;
ALTER USER 'root'@'localhost' IDENTIFIED BY '';
FLUSH PRIVILEGES;
SQL
    sudo pkill -f "mysqld_safe" || true
    sleep 2
    sudo systemctl start mysql
    echo "  root 密码已清空 ✓"
fi

# ---- 3. 导入 schema ----
echo ""
echo "[3/5] 初始化 webchat 数据库..."
mysql -u root < "$ROOT/sql/schema.sql"
echo "  完成 ✓"

# ---- 4. 更新配置（密码空，端口默认） ----
echo ""
echo "[4/5] 确认 webchat.conf..."
CONF="$ROOT/config/webchat.conf"
# 清空 mysql password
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
