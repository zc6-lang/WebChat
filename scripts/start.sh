#!/bin/bash
set -e

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

CONF="${1:-$ROOT/config/webchat.conf}"

echo "==> Starting WebChat server (config: $CONF)"
exec "$ROOT/build/webchat_server" "$CONF"
