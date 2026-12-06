# VortexCursor

**Infinite virtual cursor space for Linux & Raspberry Pi — written in pure C.**

Normally, when you move your mouse past the edge of the screen, the operating system clamps the cursor at `0` (or the screen border) and discards all further movement.

**VortexCursor** removes that wall. It tracks your cursor in an **unbounded, infinite 2D virtual coordinate space**. If you push your cursor into the left corner and keep moving the mouse 1 meter further across your desk (e.g., to `x = -50000`), VortexCursor remembers that exact negative coordinate — you must move the mouse the full 1 meter back before the visible cursor re-enters the screen and starts moving again.

Whenever you want to snap back, press your configurable **recalibration shortcut** (default: `CTRL+ALT+R`) to instantly reset the virtual cursor to the exact center of the screen.

---

## How It Works

```text
   Infinite Virtual Space (unbounded double coordinates)
   ...  -50000               0           1919              +50000  ...
   ◄─────────────────────────┬──────────────┬─────────────────────────►
                             │   Visible    │
         Negative X          │    Screen    │         Beyond Width
    (cursor waits at x=0     │  [0..1919]   │     (cursor waits at x=1919
     until you return!)      │  [0..1079]   │      until you return!)
                             └──────────────┘
                                    ▲
                        Recalibrate shortcut (CTRL+ALT+R)
                        resets virtual & visible cursor to center
```

VortexCursor operates at the Linux kernel input layer using **`evdev`** and **`uinput`**, with **zero external library dependencies**:

1. **Grabs physical mouse input** (`/dev/input/event*`) exclusively and accumulates raw `REL_X` / `REL_Y` deltas into unbounded virtual coordinates `(virtual_x, virtual_y)`.
2. **Clamps only the visible output** to `[0, width - 1] × [0, height - 1]` and emits it through a virtual pointer device (`/dev/uinput`).
3. **Passively monitors keyboards & mouse buttons** (without grabbing your keyboard) to detect your recalibration shortcut.
4. **Works everywhere on Raspberry Pi OS**: Wayland (`labwc`, `wayfire`), X11, and headless/DRM setups — plus automatic USB/Bluetooth hotplug support via `inotify`.

---

## Quick Install (Raspberry Pi OS / Debian / Ubuntu)

### Prerequisites

Install `git` and the C build toolchain if you don't already have them:

```bash
sudo apt update
sudo apt install -y git gcc make
```

### Clone & Install as a Boot Service

```bash
git clone https://github.com/cSohaib/VortexCursor.git
cd VortexCursor
sudo ./scripts/install.sh
```

The installer automatically:
- Compiles `vortexcursor` and runs the unit test suite.
- Installs the binary to `/usr/local/bin/vortexcursor`.
- Installs the default configuration to `/etc/vortexcursor/vortexcursor.conf`.
- Ensures the `uinput` kernel module loads on boot (`/etc/modules-load.d/vortexcursor.conf`).
- Installs, enables, and starts `vortexcursor.service` so it launches automatically every time your Raspberry Pi boots.

---

## Configuring the Recalibration Shortcut

All settings — including the recalibration shortcut — live in:

```text
/etc/vortexcursor/vortexcursor.conf
```

Edit it with `nano`:

```bash
sudo nano /etc/vortexcursor/vortexcursor.conf
```

Find `recalibrate_shortcut` and set it to any key, key combination, or mouse button:

```ini
# Default: Ctrl + Alt + R
recalibrate_shortcut = CTRL+ALT+R

# Other examples:
# recalibrate_shortcut = F12
# recalibrate_shortcut = SUPER+SHIFT+HOME
# recalibrate_shortcut = BTN_SIDE
# recalibrate_shortcut = CTRL+BTN_MIDDLE
```

### Not sure what a key or mouse button is called?

Run the built-in interactive key inspector and press the key or mouse button you want to use:

```bash
sudo vortexcursor --show-keys
```

### Apply Your Changes

Validate your config file first, then reload the running service **without restarting it**:

```bash
sudo vortexcursor --check-config
sudo systemctl reload vortexcursor
```

### Supported Modifiers & Keys

- **Modifiers** (automatically match either left or right side): `CTRL`, `ALT`, `SHIFT`, `SUPER` (aliases: `META`, `WIN`)
- **Specific modifiers**: `LEFTCTRL`, `RIGHTCTRL`, `LEFTALT`, `RIGHTALT`, `LEFTSHIFT`, `RIGHTSHIFT`, `LEFTMETA`, `RIGHTMETA`
- **Keys**: `A`–`Z`, `0`–`9`, `F1`–`F24`, `HOME`, `END`, `INSERT`, `DELETE`, `PAGEUP`, `PAGEDOWN`, `ESC`, `SPACE`, `ENTER`, `TAB`, `BACKSPACE`, `COMPOSE` (Context Menu key), `UP`/`DOWN`/`LEFT`/`RIGHT`, `KP0`–`KP9`, etc. (case-insensitive, optional `KEY_` prefix)
- **Mouse buttons**: `BTN_LEFT`, `BTN_RIGHT`, `BTN_MIDDLE`, `BTN_SIDE`, `BTN_EXTRA`, `BTN_FORWARD`, `BTN_BACK`
- **Raw keycodes**: Any Linux `EV_KEY` code via `CODE_<number>` (e.g., `CODE_127`, `CTRL+CODE_240`) or a bare multi-digit code (e.g., `127`)

---

## Managing the Systemd Service

VortexCursor runs as a standard `systemd` service (`vortexcursor.service`) that starts automatically on Raspberry Pi boot.

| Action | Command |
| :--- | :--- |
| Check service status | `sudo systemctl status vortexcursor` |
| Start service | `sudo systemctl start vortexcursor` |
| Stop service | `sudo systemctl stop vortexcursor` |
| Restart service | `sudo systemctl restart vortexcursor` |
| Reload config live (`SIGHUP`) | `sudo systemctl reload vortexcursor` |
| Enable on boot | `sudo systemctl enable vortexcursor` |
| Disable on boot | `sudo systemctl disable vortexcursor` |
| View live logs | `sudo journalctl -u vortexcursor -f` |
| Trigger recalibration from a script/GPIO (`SIGUSR1`) | `sudo systemctl kill -s SIGUSR1 vortexcursor` |

---

## Configuration Reference

| Option | Default | Description |
| :--- | :--- | :--- |
| `recalibrate_shortcut` | `CTRL+ALT+R` | Key/button combination that resets virtual cursor to screen center. |
| `screen_width` | `auto` | Display width in pixels (`auto` detects via Linux DRM/framebuffer). |
| `screen_height` | `auto` | Display height in pixels (`auto` detects via Linux DRM/framebuffer). |
| `sensitivity` | `1.0` | Multiplier applied to raw mouse counts (`0 < sensitivity <= 100`). |
| `mode` | `absolute` | `absolute` (recommended: drift-free, instant exact center recalibration on Wayland & X11) or `relative` (emits `REL_X`/`REL_Y`). |
| `pass_buttons_offscreen` | `true` | If `false`, mouse clicks and scroll events are suppressed while virtual coordinates are outside the visible screen. |
| `mouse_device` | `auto` | Optional explicit `/dev/input/eventX` path for a specific mouse. |
| `keyboard_device` | `auto` | Optional explicit `/dev/input/eventX` path for a specific keyboard. |
| `verbose` | `false` | Log virtual coordinates, off-screen status, and device hotplug events. |

---

## Manual Build & CLI Usage

If you want to build and test manually without installing the service:

```bash
make
make test
```

Run in the foreground with verbose coordinate output:

```bash
sudo ./build/vortexcursor -c config/vortexcursor.conf -v
```

### CLI Flags

```text
-c, --config <path>   Path to configuration file (default: /etc/vortexcursor/vortexcursor.conf)
-v, --verbose         Log virtual coordinates, recalibrations, and hotplug events
    --check-config    Validate configuration file and exit
    --list-devices    List detected mouse/keyboard devices and exit
    --show-keys       Interactively print key/button names as you press them
    --version         Print version and exit
-h, --help            Show help message and exit
```

---

## Uninstall

```bash
sudo ./scripts/uninstall.sh
```

This stops and disables the service and removes the binary and systemd unit while preserving `/etc/vortexcursor/vortexcursor.conf`.

---

## Troubleshooting

- **Cursor doesn't move or `/dev/uinput` fails to open**
  Make sure the `uinput` kernel module is loaded: `sudo modprobe uinput`.
- **Display resolution was not auto-detected**
  If you boot headless or use a custom display driver, set `screen_width` and `screen_height` explicitly in `/etc/vortexcursor/vortexcursor.conf` and restart the service (`sudo systemctl restart vortexcursor`).
- **Want to verify which devices VortexCursor sees?**
  Run `sudo vortexcursor --list-devices`.
- **Emergency stop**
  If you ever need to stop VortexCursor immediately, press `Ctrl+C` (in foreground mode) or run `sudo systemctl stop vortexcursor` — it cleanly ungrabs your physical mouse on exit.

---

## License

MIT License — see [LICENSE](LICENSE).
