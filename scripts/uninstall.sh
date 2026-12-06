#!/usr/bin/env bash
set -euo pipefail

if [[ "${EUID}" -ne 0 ]]; then
    echo "Please run this uninstaller with sudo:"
    echo "  sudo ./scripts/uninstall.sh"
    exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

echo "==> Stopping and disabling vortexcursor.service..."
systemctl disable --now vortexcursor.service 2>/dev/null || true

echo "==> Removing installed files..."
make -C "${REPO_DIR}" uninstall
rm -f /etc/modules-load.d/vortexcursor.conf
systemctl daemon-reload

echo ""
echo "VortexCursor has been uninstalled."
echo "Note: /etc/vortexcursor/vortexcursor.conf was preserved. Remove it manually if desired."
