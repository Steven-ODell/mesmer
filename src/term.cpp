#include "term.hpp"

#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <cstring>

namespace term {
volatile std::sig_atomic_t resized = 0, quit = 0;

namespace {
termios saved;
bool active = false;
std::string pending;

const char kEnter[] = "\x1b[?1049h\x1b[?25l\x1b[?7l\x1b[?1000h\x1b[?1002h\x1b[?1006h";
const char kLeave[] = "\x1b[?1006l\x1b[?1002l\x1b[?1000l\x1b[?7h\x1b[0m\x1b[?25h\x1b[?1049l";

void onWinch(int) { resized = 1; }
void onQuit(int) { quit = 1; }
void onCrash(int sig) {
  restore();
  std::signal(sig, SIG_DFL);
  std::raise(sig);
}

void writeAll(const char* p, size_t n) {
  while (n > 0) {
    ssize_t w = ::write(STDOUT_FILENO, p, n);
    if (w < 0) {
      if (errno == EINTR || errno == EAGAIN) continue;
      return;
    }
    p += w;
    n -= (size_t)w;
  }
}

// Parses one event from the front of pending. Returns bytes consumed, 0 if
// the sequence is incomplete.
size_t parseOne(Event& e, bool flushEsc) {
  const std::string& b = pending;
  unsigned char c = (unsigned char)b[0];
  e = Event{};
  if (c != 0x1b) {
    if (c == '\r' || c == '\n') e.key = K_ENTER;
    else if (c == '\t') e.key = K_TAB;
    else if (c == 0x7f || c == 8) e.key = K_BS;
    else if (c < 0x80) e.key = c;
    else {
      int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
      if (b.size() < (size_t)extra + 1) return 0;
      int cp = c & (0x3F >> extra);
      for (int k = 1; k <= extra; k++) cp = (cp << 6) | ((unsigned char)b[k] & 0x3F);
      e.key = cp;
      return (size_t)extra + 1;
    }
    return 1;
  }
  if (b.size() == 1) {
    if (!flushEsc) return 0;
    e.key = K_ESC;
    return 1;
  }
  if (b[1] == 'O') {
    if (b.size() < 3) return 0;
    switch (b[2]) {
      case 'A': e.key = K_UP; break;
      case 'B': e.key = K_DOWN; break;
      case 'C': e.key = K_RIGHT; break;
      case 'D': e.key = K_LEFT; break;
      case 'H': e.key = K_HOME; break;
      case 'F': e.key = K_END; break;
      default: e.key = K_NONE;
    }
    return 3;
  }
  if (b[1] == 0x1b) {  // ESC followed by another sequence: a lone ESC
    e.key = K_ESC;
    return 1;
  }
  if (b[1] != '[') {  // alt+key: report the key
    e.key = (unsigned char)b[1] >= 0x20 ? (unsigned char)b[1] : K_NONE;
    return 2;
  }
  // CSI: ESC [ params final
  size_t i = 2;
  bool mouse = i < b.size() && b[i] == '<';
  if (mouse) i++;
  while (i < b.size() && ((b[i] >= '0' && b[i] <= '9') || b[i] == ';')) i++;
  if (i >= b.size()) return 0;
  char fin = b[i];
  std::string params = b.substr(mouse ? 3 : 2, i - (mouse ? 3 : 2));
  int p[4] = {0, 0, 0, 0}, np = 0;
  {
    const char* s = params.c_str();
    while (*s && np < 4) {
      p[np++] = std::atoi(s);
      const char* semi = std::strchr(s, ';');
      if (!semi) break;
      s = semi + 1;
    }
  }
  if (mouse) {
    e.type = Event::MOUSE;
    int code = p[0];
    e.mx = p[1] - 1;
    e.my = p[2] - 1;
    e.shift = code & 4;
    if (code & 64) {
      e.wheel = (code & 1) ? 1 : -1;
    } else {
      e.button = code & 3;
      e.drag = code & 32;
      e.press = fin == 'M';
    }
    return i + 1;
  }
  int mod = np >= 2 ? p[1] : 1;
  e.shift = ((mod - 1) & 1) != 0;
  switch (fin) {
    case 'A': e.key = K_UP; break;
    case 'B': e.key = K_DOWN; break;
    case 'C': e.key = K_RIGHT; break;
    case 'D': e.key = K_LEFT; break;
    case 'H': e.key = K_HOME; break;
    case 'F': e.key = K_END; break;
    case 'Z': e.key = K_BTAB; break;
    case '~':
      switch (p[0]) {
        case 1: case 7: e.key = K_HOME; break;
        case 4: case 8: e.key = K_END; break;
        case 5: e.key = K_PGUP; break;
        case 6: e.key = K_PGDN; break;
        default: e.key = K_NONE;
      }
      break;
    default: e.key = K_NONE;
  }
  return i + 1;
}
}  // namespace

bool init() {
  if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) return false;
  if (tcgetattr(STDIN_FILENO, &saved) != 0) return false;
  termios raw = saved;
  raw.c_iflag &= ~(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
  raw.c_oflag &= ~(OPOST);
  raw.c_cflag |= CS8;
  raw.c_lflag &= ~(ECHO | ICANON | IEXTEN | ISIG);
  raw.c_cc[VMIN] = 0;
  raw.c_cc[VTIME] = 0;
  tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
  active = true;
  writeAll(kEnter, sizeof kEnter - 1);
  std::signal(SIGWINCH, onWinch);
  std::signal(SIGTERM, onQuit);
  std::signal(SIGHUP, onQuit);
  std::signal(SIGINT, onQuit);
  std::signal(SIGSEGV, onCrash);
  std::signal(SIGABRT, onCrash);
  std::signal(SIGFPE, onCrash);
  std::atexit(restore);
  return true;
}

void restore() {
  if (!active) return;
  active = false;
  writeAll(kLeave, sizeof kLeave - 1);
  tcsetattr(STDIN_FILENO, TCSAFLUSH, &saved);
}

Size size() {
  Size s;
  winsize ws{};
  if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
    s.cols = ws.ws_col;
    s.rows = ws.ws_row;
    s.xpix = ws.ws_xpixel;
    s.ypix = ws.ws_ypixel;
  }
  return s;
}

void write(const std::string& s) { writeAll(s.data(), s.size()); }

std::vector<Event> read(int timeoutMs) {
  std::vector<Event> out;
  pollfd pfd{STDIN_FILENO, POLLIN, 0};
  if (poll(&pfd, 1, std::max(0, timeoutMs)) > 0) {
    char buf[4096];
    ssize_t n;
    while ((n = ::read(STDIN_FILENO, buf, sizeof buf)) > 0) pending.append(buf, (size_t)n);
  }
  // A lone ESC might be the start of a sequence split across reads.
  if (pending == "\x1b") {
    pollfd p2{STDIN_FILENO, POLLIN, 0};
    if (poll(&p2, 1, 15) > 0) {
      char buf[256];
      ssize_t n = ::read(STDIN_FILENO, buf, sizeof buf);
      if (n > 0) pending.append(buf, (size_t)n);
    }
  }
  while (!pending.empty()) {
    Event e;
    size_t used = parseOne(e, true);
    if (used == 0) {
      if (pending.size() > 64) pending.clear();  // garbage, drop it
      break;
    }
    pending.erase(0, used);
    if (e.type == Event::MOUSE || e.key != K_NONE) out.push_back(e);
  }
  return out;
}
}  // namespace term
