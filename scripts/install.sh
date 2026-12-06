#!/usr/bin/env bash
set -euo pipefail

if [[ "${EUID}" -ne 0 ]]; then
    echo "Please run this installer with sudo:"
    echo "  sudo ./scripts/install.sh"
    exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

echo "==> Building VortexCursor..."
make -C "${REPO_DIR}" clean
make -C "${REPO_DIR}"
make -C "${REPO_DIR}" test

echo "==> Installing binary, config, and systemd service..."
make -C "${REPO_DIR}" install

echo "==> Ensuring uinput kernel module loads on boot..."
modprobe uinput || true
if [[ ! -f /etc/modules-load.d/vortexcursor.conf ]]; then
    echo "uinput" > /etc/modules-load.d/vortexcursor.conf
fi

echo "==> Enabling and starting vortexcursor.service..."
systemctl daemon-reload
systemctl enable --now vortexcursor.service

echo ""
echo "VortexCursor is installed and running!"
echo "  Config file : /etc/vortexcursor/vortexcursor.conf"
echo "  Service     : sudo systemctl status vortexcursor"
echo "  Logs        : sudo journalctl -u vortexcursor -f"
echo "  Reload cfg  : sudo systemctl reload vortexcursor"
