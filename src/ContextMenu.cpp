#include "ContextMenu.hpp"

#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <sys/wait.h>
#include <unistd.h>

namespace {

std::string escapeJson(const std::string &s) {
    std::ostringstream oss;
    for (unsigned char c : s) {
        switch (c) {
        case '\"': oss << "\\\""; break;
        case '\\': oss << "\\\\"; break;
        case '\b': oss << "\\b"; break;
        case '\f': oss << "\\f"; break;
        case '\n': oss << "\\n"; break;
        case '\r': oss << "\\r"; break;
        case '\t': oss << "\\t"; break;
        default:
            if (c < 0x20) {
                oss << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(c);
            } else {
                oss << static_cast<char>(c);
            }
            break;
        }
    }
    return oss.str();
}

std::string serializeMenuState(const MenuState &state) {
    std::ostringstream oss;
    oss << "{";
    oss << "\"cursorX\":" << state.cursorX << ",";
    oss << "\"cursorY\":" << state.cursorY << ",";
    oss << "\"allowWalk\":" << (state.allowWalk ? "true" : "false") << ",";
    oss << "\"clickThrough\":" << (state.clickThrough ? "true" : "false") << ",";
    oss << "\"scale\":" << std::fixed << std::setprecision(2) << state.scale << ",";

    oss << "\"skins\":[";
    for (size_t i = 0; i < state.skins.size(); ++i) {
        if (i > 0) oss << ",";
        oss << "{\"index\":" << state.skins[i].index
            << ",\"label\":\"" << escapeJson(state.skins[i].label) << "\""
            << ",\"active\":" << (state.skins[i].active ? "true" : "false") << "}";
    }
    oss << "],";

    oss << "\"animations\":[";
    for (size_t i = 0; i < state.animations.size(); ++i) {
        if (i > 0) oss << ",";
        oss << "{\"name\":\"" << escapeJson(state.animations[i].name) << "\""
            << ",\"label\":\"" << escapeJson(state.animations[i].label) << "\""
            << ",\"active\":" << (state.animations[i].active ? "true" : "false") << "}";
    }
    oss << "]";
    oss << "}";
    return oss.str();
}

const char *kMenuScript = R"PY(
import json
import signal
import sys
import gi

gi.require_version('Gtk', '3.0')
gi.require_version('Gdk', '3.0')
from gi.repository import Gtk, Gdk, GLib

signal.signal(signal.SIGINT, signal.SIG_DFL)
signal.signal(signal.SIGTERM, signal.SIG_DFL)

try:
    data = json.load(sys.stdin)
except Exception:
    sys.exit(1)

selected = []

def choose(action):
    selected.append(action)

menu = Gtk.Menu()

# 1. Switch Model submenu
skins = data.get('skins', [])
if skins:
    skin_root = Gtk.MenuItem(label='更换模型')
    skin_sub = Gtk.Menu()
    for s in skins:
        item = Gtk.CheckMenuItem(label=s['label'])
        item.set_draw_as_radio(True)
        if s.get('active'):
            item.set_active(True)
        idx = s['index']
        item.connect('activate', lambda _w, i=idx: choose(f'skin:{i}'))
        skin_sub.append(item)
    skin_root.set_submenu(skin_sub)
    menu.append(skin_root)

# 2. Switch Animation submenu
anims = data.get('animations', [])
if anims:
    anim_root = Gtk.MenuItem(label='切换动作')
    anim_sub = Gtk.Menu()
    for a in anims:
        item = Gtk.CheckMenuItem(label=a['label'])
        item.set_draw_as_radio(True)
        if a.get('active'):
            item.set_active(True)
        name = a['name']
        item.connect('activate', lambda _w, n=name: choose(f'anim:{n}'))
        anim_sub.append(item)
    anim_root.set_submenu(anim_sub)
    menu.append(anim_root)

menu.append(Gtk.SeparatorMenuItem())

# 3. Auto-walk toggle
walk_item = Gtk.CheckMenuItem(label='自动散步')
walk_item.set_active(bool(data.get('allowWalk', True)))
walk_item.connect('activate', lambda _w: choose('toggle_walk'))
menu.append(walk_item)

# 3b. Click-through toggle
ct_item = Gtk.CheckMenuItem(label='鼠标穿透 (按住 Alt 可临时操作)')
ct_item.set_active(bool(data.get('clickThrough', False)))
ct_item.connect('activate', lambda _w: choose('toggle_click_through'))
menu.append(ct_item)

# 4. Flip facing
flip_item = Gtk.MenuItem(label='翻转朝向')
flip_item.connect('activate', lambda _w: choose('flip'))
menu.append(flip_item)

# 5. Scale submenu
cur_scale = float(data.get('scale', 1.0))
scale_root = Gtk.MenuItem(label=f'缩放大小 ({int(round(cur_scale * 100))}%)')
scale_sub = Gtk.Menu()

zoom_in = Gtk.MenuItem(label='放大 (+10%)')
zoom_in.connect('activate', lambda _w: choose('scale_delta:0.1'))
scale_sub.append(zoom_in)

zoom_out = Gtk.MenuItem(label='缩小 (-10%)')
zoom_out.connect('activate', lambda _w: choose('scale_delta:-0.1'))
scale_sub.append(zoom_out)

scale_sub.append(Gtk.SeparatorMenuItem())
for preset, text in [(0.6, '60%'), (0.8, '80%'), (1.0, '100% (默认)'), (1.3, '130%'), (1.6, '160%'), (2.0, '200%')]:
    p_item = Gtk.CheckMenuItem(label=text)
    p_item.set_draw_as_radio(True)
    if abs(cur_scale - preset) < 0.05:
        p_item.set_active(True)
    p_item.connect('activate', lambda _w, v=preset: choose(f'scale_set:{v}'))
    scale_sub.append(p_item)

scale_root.set_submenu(scale_sub)
menu.append(scale_root)

menu.append(Gtk.SeparatorMenuItem())

# 6. Quit
quit_item = Gtk.MenuItem(label='退出程序')
quit_item.connect('activate', lambda _w: choose('quit'))
menu.append(quit_item)

menu.show_all()

def on_deactivate(_m):
    GLib.idle_add(Gtk.main_quit)

menu.connect('deactivate', on_deactivate)

# Position anchor window at current pointer (GDK coordinates)
px = int(data.get('cursorX', 200))
py = int(data.get('cursorY', 200))
display = Gdk.Display.get_default()
seat = display.get_default_seat() if display else None
pointer = seat.get_pointer() if seat else None
if pointer:
    _scr, gx, gy = pointer.get_position()
    px, py = gx, gy

win = Gtk.Window(type=Gtk.WindowType.POPUP)
win.set_default_size(1, 1)
win.set_skip_taskbar_hint(True)
win.set_skip_pager_hint(True)
win.set_keep_above(True)
win.move(px, py)
win.show()

def popup_now():
    rect = Gdk.Rectangle()
    rect.x = 0
    rect.y = 0
    rect.width = 1
    rect.height = 1
    ev = Gdk.Event.new(Gdk.EventType.BUTTON_PRESS)
    ev.window = win.get_window()
    ev.time = Gdk.CURRENT_TIME
    ev.button = 3
    if pointer:
        ev.set_device(pointer)
    menu.popup_at_rect(win.get_window(), rect, Gdk.Gravity.SOUTH_WEST, Gdk.Gravity.NORTH_WEST, ev)
    return False

GLib.idle_add(popup_now)
Gtk.main()

if selected:
    sys.stdout.write(selected[-1] + '\n')
    sys.stdout.flush()
)PY";

} // namespace

ContextMenu::~ContextMenu() {
    close();
}

bool ContextMenu::open(const MenuState &state) {
    close();

    int inPipe[2] = {-1, -1};
    int outPipe[2] = {-1, -1};
    if (pipe(inPipe) != 0) {
        return false;
    }
    if (pipe(outPipe) != 0) {
        ::close(inPipe[0]);
        ::close(inPipe[1]);
        return false;
    }

    pid_t pid = fork();
    if (pid < 0) {
        ::close(inPipe[0]);
        ::close(inPipe[1]);
        ::close(outPipe[0]);
        ::close(outPipe[1]);
        return false;
    }

    if (pid == 0) {
        // Child process
        dup2(inPipe[0], STDIN_FILENO);
        dup2(outPipe[1], STDOUT_FILENO);
        ::close(inPipe[0]);
        ::close(inPipe[1]);
        ::close(outPipe[0]);
        ::close(outPipe[1]);

        const char *argv[] = {"python3", "-c", kMenuScript, nullptr};
        execvp("python3", const_cast<char *const *>(argv));
        _exit(127);
    }

    // Parent process
    ::close(inPipe[0]);
    ::close(outPipe[1]);

    // Write JSON menu config to child stdin
    std::string payload = serializeMenuState(state);
    const char *ptr = payload.data();
    size_t remaining = payload.size();
    while (remaining > 0) {
        ssize_t written = ::write(inPipe[1], ptr, remaining);
        if (written > 0) {
            ptr += written;
            remaining -= static_cast<size_t>(written);
        } else if (written < 0 && errno == EINTR) {
            continue;
        } else {
            break;
        }
    }
    ::close(inPipe[1]);

    // Set stdout pipe non-blocking
    int flags = fcntl(outPipe[0], F_GETFL, 0);
    if (flags >= 0) {
        fcntl(outPipe[0], F_SETFL, flags | O_NONBLOCK);
    }

    pid_ = pid;
    readFd_ = outPipe[0];
    buffer_.clear();
    return true;
}

bool ContextMenu::pollAction(std::string &outAction) {
    if (readFd_ < 0 && pid_ <= 0) {
        return false;
    }

    bool eof = false;
    if (readFd_ >= 0) {
        char buf[256];
        while (true) {
            ssize_t n = ::read(readFd_, buf, sizeof(buf));
            if (n > 0) {
                buffer_.append(buf, static_cast<size_t>(n));
            } else if (n == 0) {
                eof = true;
                break;
            } else if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            } else if (errno == EINTR) {
                continue;
            } else {
                eof = true;
                break;
            }
        }
    }

    // Check if we received a complete action line
    size_t nl = buffer_.find('\n');
    if (nl != std::string::npos) {
        outAction = buffer_.substr(0, nl);
        if (!outAction.empty() && outAction.back() == '\r') {
            outAction.pop_back();
        }
        close();
        return !outAction.empty();
    }

    if (eof) {
        std::string leftover = buffer_;
        close();
        if (!leftover.empty()) {
            outAction = leftover;
            return true;
        }
        return false;
    }

    // Reap child if it exited without writing anything
    if (pid_ > 0) {
        int status = 0;
        pid_t res = waitpid(pid_, &status, WNOHANG);
        if (res == pid_) {
            pid_ = -1;
            if (readFd_ >= 0) {
                ::close(readFd_);
                readFd_ = -1;
            }
            buffer_.clear();
        }
    }

    return false;
}

void ContextMenu::close() {
    if (readFd_ >= 0) {
        ::close(readFd_);
        readFd_ = -1;
    }
    if (pid_ > 0) {
        int status = 0;
        pid_t res = waitpid(pid_, &status, WNOHANG);
        if (res == 0) {
            kill(pid_, SIGTERM);
            waitpid(pid_, &status, 0);
        }
        pid_ = -1;
    }
    buffer_.clear();
}
