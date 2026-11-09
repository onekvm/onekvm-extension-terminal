#include <arpa/inet.h>
#include <fcntl.h>
#include <grp.h>
#include <poll.h>
#include <pwd.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

#ifdef ONEKVM_CODEX
constexpr bool kCodex = true;
#else
constexpr bool kCodex = false;
#endif
constexpr const char *kSocketName = kCodex ? "codex.sock" : "terminal.sock";
constexpr const char *kWsMagic = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
constexpr std::size_t kMaxHttp = 8192;
constexpr std::size_t kMaxFrame = 64 * 1024;
constexpr int kMaxSessions = kCodex ? 1 : 4;
volatile sig_atomic_t g_running = 1;

void OnStop(int) { g_running = 0; }

std::string ReadStream(std::istream &input) {
  std::ostringstream buffer;
  buffer << input.rdbuf();
  return buffer.str();
}

std::size_t JsonValueOffset(std::string_view json, std::string_view key) {
  std::string needle(1, '"');
  needle.append(key);
  needle.push_back('"');
  std::size_t cursor = json.find(needle);
  if (cursor == std::string_view::npos)
    return cursor;
  cursor += needle.size();
  while (cursor < json.size() &&
         std::isspace(static_cast<unsigned char>(json[cursor])))
    ++cursor;
  if (cursor >= json.size() || json[cursor] != ':')
    return std::string_view::npos;
  ++cursor;
  while (cursor < json.size() &&
         std::isspace(static_cast<unsigned char>(json[cursor])))
    ++cursor;
  return cursor;
}

std::string JsonStringField(std::string_view json, std::string_view key) {
  std::size_t cursor = JsonValueOffset(json, key);
  if (cursor == std::string_view::npos || cursor >= json.size() ||
      json[cursor] != '"')
    return {};
  ++cursor;
  std::string value;
  while (cursor < json.size() && json[cursor] != '"') {
    if (json[cursor] == '\\') {
      ++cursor;
      if (cursor >= json.size())
        return {};
      switch (json[cursor]) {
      case '"':
      case '\\':
      case '/':
        value.push_back(json[cursor]);
        break;
      case 'b':
        value.push_back('\b');
        break;
      case 'f':
        value.push_back('\f');
        break;
      case 'n':
        value.push_back('\n');
        break;
      case 'r':
        value.push_back('\r');
        break;
      case 't':
        value.push_back('\t');
        break;
      default:
        return {};
      }
    } else {
      value.push_back(json[cursor]);
    }
    ++cursor;
  }
  return cursor < json.size() ? value : std::string();
}

bool JsonBoolField(std::string_view json, std::string_view key, bool fallback) {
  const std::size_t cursor = JsonValueOffset(json, key);
  if (cursor == std::string_view::npos)
    return fallback;
  if (json.compare(cursor, 4, "true") == 0)
    return true;
  if (json.compare(cursor, 5, "false") == 0)
    return false;
  return fallback;
}

std::string_view JsonObjectField(std::string_view json, std::string_view key) {
  const std::size_t begin = JsonValueOffset(json, key);
  if (begin == std::string_view::npos || json[begin] != '{')
    return {};
  std::size_t depth = 0;
  bool in_string = false;
  bool escaped = false;
  for (std::size_t cursor = begin; cursor < json.size(); ++cursor) {
    const char character = json[cursor];
    if (in_string) {
      if (escaped) {
        escaped = false;
      } else if (character == '\\') {
        escaped = true;
      } else if (character == '"') {
        in_string = false;
      }
      continue;
    }
    if (character == '"') {
      in_string = true;
    } else if (character == '{') {
      ++depth;
    } else if (character == '}' && --depth == 0) {
      return json.substr(begin, cursor - begin + 1);
    }
  }
  return {};
}

bool JsonStringArrayContains(std::string_view json, std::string_view key,
                             std::string_view value) {
  const std::size_t begin = JsonValueOffset(json, key);
  if (begin == std::string_view::npos || json[begin] != '[')
    return false;
  const std::size_t end = json.find(']', begin + 1);
  if (end == std::string_view::npos)
    return false;
  const std::string needle = "\"" + std::string(value) + "\"";
  return json.substr(begin + 1, end - begin - 1).find(needle) !=
         std::string_view::npos;
}

std::string EnsureAction(bool run_as_root) {
  if (kCodex)
    return R"({"type":"ensure","name":"codex","command":["bin/onekvm-codex","--serve"],"restart":"on-failure"})";
  std::ostringstream action;
  action
      << R"({"type":"ensure","name":"terminal","command":["bin/onekvm-terminal","--serve"],"environment":{"ONEKVM_TERMINAL_RUN_AS_ROOT":")"
      << (run_as_root ? "1" : "0")
      << R"("},"restart":"on-failure"})";
  return action.str();
}

int Controller() {
  const std::string input = ReadStream(std::cin);
  if (input.empty() || input.size() > (1U << 20)) {
    std::cerr << "terminal controller input must contain at most 1 MiB\n";
    return 1;
  }
  const std::string event = JsonStringField(input, "event");
  const bool enabled = JsonBoolField(input, "enabled", false);
  const bool run_as_root =
      JsonBoolField(JsonObjectField(input, "settings"), "run_as_root", false);
  if (event != "enable" && event != "disable" &&
      event != "config_changed" && event != "reconcile") {
    std::cerr << "unsupported controller event " << event << '\n';
    return 1;
  }
  if (!enabled || event == "disable") {
    std::cout << R"({"actions":[{"type":"remove_all"}]})" << '\n';
    return 0;
  }
  if (event == "config_changed") {
    std::cout << R"({"actions":[)";
    if (!kCodex && JsonStringArrayContains(input, "changed_keys", "run_as_root"))
      std::cout << R"({"type":"remove","name":"terminal"},)";
    std::cout << EnsureAction(run_as_root) << "]}\n";
    return 0;
  }
  std::cout << R"({"actions":[)" << EnsureAction(run_as_root) << "]}\n";
  return 0;
}

void Sha1(const std::uint8_t *data, std::size_t length, std::uint8_t out[20]) {
  std::uint32_t h0 = 0x67452301, h1 = 0xEFCDAB89, h2 = 0x98BADCFE,
                h3 = 0x10325476, h4 = 0xC3D2E1F0;
  const std::uint64_t bit_length = static_cast<std::uint64_t>(length) * 8;
  std::vector<std::uint8_t> message(data, data + length);
  message.push_back(0x80);
  while ((message.size() % 64) != 56)
    message.push_back(0);
  for (int i = 7; i >= 0; --i)
    message.push_back(static_cast<std::uint8_t>((bit_length >> (i * 8)) & 0xff));
  const auto rotate_left = [](std::uint32_t value, int bits) {
    return (value << bits) | (value >> (32 - bits));
  };
  for (std::size_t offset = 0; offset < message.size(); offset += 64) {
    std::uint32_t words[80];
    for (int index = 0; index < 16; ++index) {
      words[index] =
          (static_cast<std::uint32_t>(message[offset + index * 4]) << 24) |
          (static_cast<std::uint32_t>(message[offset + index * 4 + 1]) << 16) |
          (static_cast<std::uint32_t>(message[offset + index * 4 + 2]) << 8) |
          static_cast<std::uint32_t>(message[offset + index * 4 + 3]);
    }
    for (int index = 16; index < 80; ++index)
      words[index] = rotate_left(words[index - 3] ^ words[index - 8] ^
                                     words[index - 14] ^ words[index - 16],
                                 1);
    std::uint32_t a = h0, b = h1, c = h2, d = h3, e = h4;
    for (int index = 0; index < 80; ++index) {
      std::uint32_t function = 0;
      std::uint32_t constant = 0;
      if (index < 20) {
        function = (b & c) | ((~b) & d);
        constant = 0x5A827999;
      } else if (index < 40) {
        function = b ^ c ^ d;
        constant = 0x6ED9EBA1;
      } else if (index < 60) {
        function = (b & c) | (b & d) | (c & d);
        constant = 0x8F1BBCDC;
      } else {
        function = b ^ c ^ d;
        constant = 0xCA62C1D6;
      }
      const std::uint32_t next =
          rotate_left(a, 5) + function + e + constant + words[index];
      e = d;
      d = c;
      c = rotate_left(b, 30);
      b = a;
      a = next;
    }
    h0 += a;
    h1 += b;
    h2 += c;
    h3 += d;
    h4 += e;
  }
  const std::uint32_t digest[5] = {h0, h1, h2, h3, h4};
  for (int index = 0; index < 5; ++index) {
    out[index * 4] = static_cast<std::uint8_t>(digest[index] >> 24);
    out[index * 4 + 1] = static_cast<std::uint8_t>(digest[index] >> 16);
    out[index * 4 + 2] = static_cast<std::uint8_t>(digest[index] >> 8);
    out[index * 4 + 3] = static_cast<std::uint8_t>(digest[index]);
  }
}

std::string Base64(const std::uint8_t *data, std::size_t length) {
  static constexpr char kTable[] =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string output;
  output.reserve(((length + 2) / 3) * 4);
  for (std::size_t index = 0; index < length; index += 3) {
    const std::uint32_t value =
        (static_cast<std::uint32_t>(data[index]) << 16) |
        ((index + 1 < length ? data[index + 1] : 0) << 8) |
        (index + 2 < length ? data[index + 2] : 0);
    output.push_back(kTable[(value >> 18) & 63]);
    output.push_back(kTable[(value >> 12) & 63]);
    output.push_back(index + 1 < length ? kTable[(value >> 6) & 63] : '=');
    output.push_back(index + 2 < length ? kTable[value & 63] : '=');
  }
  return output;
}

bool HeaderEquals(std::string_view left, std::string_view right) {
  if (left.size() != right.size())
    return false;
  for (std::size_t index = 0; index < left.size(); ++index) {
    if (std::tolower(static_cast<unsigned char>(left[index])) !=
        std::tolower(static_cast<unsigned char>(right[index])))
      return false;
  }
  return true;
}

std::string HeaderValue(std::string_view request, std::string_view name) {
  std::size_t line = 0;
  while (line < request.size()) {
    const std::size_t end = request.find("\r\n", line);
    if (end == std::string_view::npos)
      break;
    const std::string_view row = request.substr(line, end - line);
    const std::size_t colon = row.find(':');
    if (colon != std::string_view::npos &&
        HeaderEquals(row.substr(0, colon), name)) {
      std::size_t begin = colon + 1;
      while (begin < row.size() && (row[begin] == ' ' || row[begin] == '\t'))
        ++begin;
      return std::string(row.substr(begin));
    }
    line = end + 2;
  }
  return {};
}

std::string QueryValue(std::string_view target, std::string_view key) {
  const std::size_t query = target.find('?');
  if (query == std::string_view::npos)
    return {};
  std::string_view rest = target.substr(query + 1);
  while (!rest.empty()) {
    const std::size_t ampersand = rest.find('&');
    const std::string_view pair =
        ampersand == std::string_view::npos ? rest
                                            : rest.substr(0, ampersand);
    const std::size_t equals = pair.find('=');
    if (equals != std::string_view::npos && pair.substr(0, equals) == key)
      return std::string(pair.substr(equals + 1));
    if (ampersand == std::string_view::npos)
      break;
    rest = rest.substr(ampersand + 1);
  }
  return {};
}

int ParsePositive(const std::string &text, int fallback, int maximum) {
  if (text.empty())
    return fallback;
  int value = 0;
  for (const unsigned char character : text) {
    if (!std::isdigit(character))
      return fallback;
    value = value * 10 + (character - '0');
    if (value > maximum)
      return maximum;
  }
  return value < 1 ? fallback : value;
}

int JsonPositiveField(std::string_view json, std::string_view key, int fallback,
                      int maximum) {
  std::size_t cursor = JsonValueOffset(json, key);
  if (cursor == std::string_view::npos || cursor >= json.size() ||
      !std::isdigit(static_cast<unsigned char>(json[cursor])))
    return fallback;
  int value = 0;
  while (cursor < json.size() &&
         std::isdigit(static_cast<unsigned char>(json[cursor]))) {
    value = value * 10 + (json[cursor] - '0');
    if (value > maximum)
      return maximum;
    ++cursor;
  }
  return value < 1 ? fallback : value;
}

bool WriteAll(int descriptor, const void *data, std::size_t length) {
  const auto *bytes = static_cast<const std::uint8_t *>(data);
  std::size_t written = 0;
  while (written < length) {
    const ssize_t count =
        write(descriptor, bytes + written, length - written);
    if (count < 0) {
      if (errno == EINTR)
        continue;
      return false;
    }
    if (count == 0)
      return false;
    written += static_cast<std::size_t>(count);
  }
  return true;
}

bool ReadExact(int descriptor, void *data, std::size_t length) {
  auto *bytes = static_cast<std::uint8_t *>(data);
  std::size_t received = 0;
  while (received < length) {
    const ssize_t count =
        read(descriptor, bytes + received, length - received);
    if (count < 0) {
      if (errno == EINTR)
        continue;
      return false;
    }
    if (count == 0)
      return false;
    received += static_cast<std::size_t>(count);
  }
  return true;
}

bool SendHttp(int descriptor, int status, const char *reason,
              const char *body) {
  char header[256];
  const int body_length = static_cast<int>(std::strlen(body));
  const int count = std::snprintf(
      header, sizeof(header),
      "HTTP/1.1 %d %s\r\nContent-Type: text/plain\r\n"
      "Content-Length: %d\r\nConnection: close\r\n\r\n",
      status, reason, body_length);
  if (count < 0 || static_cast<std::size_t>(count) >= sizeof(header))
    return false;
  return WriteAll(descriptor, header, static_cast<std::size_t>(count)) &&
         WriteAll(descriptor, body, static_cast<std::size_t>(body_length));
}

bool SendWsFrame(int descriptor, std::uint8_t opcode, const void *data,
                 std::size_t length) {
  std::uint8_t header[10];
  header[0] = static_cast<std::uint8_t>(0x80 | opcode);
  std::size_t header_length = 2;
  if (length < 126) {
    header[1] = static_cast<std::uint8_t>(length);
  } else if (length <= 0xffff) {
    header[1] = 126;
    header[2] = static_cast<std::uint8_t>(length >> 8);
    header[3] = static_cast<std::uint8_t>(length);
    header_length = 4;
  } else {
    return false;
  }
  return WriteAll(descriptor, header, header_length) &&
         (length == 0 || WriteAll(descriptor, data, length));
}

bool ReadWsFrame(int descriptor, std::uint8_t &opcode,
                 std::string &payload) {
  std::uint8_t header[2];
  if (!ReadExact(descriptor, header, sizeof(header)))
    return false;
  if ((header[0] & 0x80) == 0 || (header[0] & 0x70) != 0)
    return false;
  opcode = header[0] & 0x0f;
  if ((header[1] & 0x80) == 0)
    return false;
  std::uint64_t length = header[1] & 0x7f;
  if (length == 126) {
    std::uint8_t extended[2];
    if (!ReadExact(descriptor, extended, sizeof(extended)))
      return false;
    length = (static_cast<std::uint64_t>(extended[0]) << 8) | extended[1];
  } else if (length == 127) {
    return false;
  }
  if (length > kMaxFrame || ((opcode & 0x08) != 0 && length > 125))
    return false;
  std::uint8_t mask[4];
  if (!ReadExact(descriptor, mask, sizeof(mask)))
    return false;
  payload.assign(static_cast<std::size_t>(length), '\0');
  if (length > 0 &&
      !ReadExact(descriptor, payload.data(), static_cast<std::size_t>(length)))
    return false;
  for (std::size_t index = 0; index < payload.size(); ++index) {
    payload[index] =
        static_cast<char>(static_cast<unsigned char>(payload[index]) ^
                          mask[index % 4]);
  }
  return true;
}

void ApplyWinsize(int descriptor, int columns, int rows) {
  if (columns < 2 || rows < 2)
    return;
  struct winsize size {};
  size.ws_col = static_cast<unsigned short>(columns);
  size.ws_row = static_cast<unsigned short>(rows);
  (void)ioctl(descriptor, TIOCSWINSZ, &size);
}

int OpenPty(int columns, int rows) {
  const int master = posix_openpt(O_RDWR | O_NOCTTY | O_CLOEXEC);
  if (master < 0)
    return -1;
  if (grantpt(master) != 0 || unlockpt(master) != 0) {
    close(master);
    return -1;
  }
  ApplyWinsize(master, columns, rows);
  return master;
}

bool DropToExtensionUser() {
  if (geteuid() != 0)
    return true;
  passwd *account = getpwnam("onekvm-extension");
  if (account == nullptr)
    return false;
  if (initgroups(account->pw_name, account->pw_gid) != 0 ||
      setgid(account->pw_gid) != 0 || setuid(account->pw_uid) != 0)
    return false;
  return true;
}

// The host creates a root-owned launcher so we can use the existing codex
// account and HOME. Drop the entire WebSocket server before accepting input;
// neither a browser nor Codex ever controls a privileged shell.
bool DropToCodex(const std::string &socket_path) {
  const passwd *account = getpwnam("codex");
  if (!account || account->pw_uid == 0 || !account->pw_dir[0])
    return false;
  const uid_t uid = account->pw_uid;
  const gid_t gid = account->pw_gid;
  const std::string home = account->pw_dir;
  const group *extension_group = getgrnam("onekvm-extension");
  if (!extension_group)
    return false;
  if (geteuid() == 0) {
    if (chown(socket_path.c_str(), uid, extension_group->gr_gid) != 0 ||
        initgroups("codex", gid) != 0 || setresgid(gid, gid, gid) != 0 ||
        setresuid(uid, uid, uid) != 0)
      return false;
  }
  if (getuid() != uid || geteuid() != uid ||
      prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0)
    return false;
  // Do not inherit the host's tokens, provider keys, HOME or PATH.
  if (clearenv() != 0 || chdir(home.c_str()) != 0)
    return false;
  umask(0077);
  return setenv("HOME", home.c_str(), 1) == 0 &&
         setenv("USER", "codex", 1) == 0 &&
         setenv("LOGNAME", "codex", 1) == 0 &&
         setenv("SHELL", "/bin/sh", 1) == 0 &&
         setenv("PATH", "/usr/bin:/bin:/usr/sbin:/sbin", 1) == 0 &&
         setenv("LANG", "C.UTF-8", 1) == 0;
}

pid_t SpawnShell(int master, bool run_as_root) {
  const char *slave_path = ptsname(master);
  if (slave_path == nullptr)
    return -1;
  const pid_t child = fork();
  if (child != 0)
    return child;
  if (setsid() < 0)
    _exit(127);
  const int slave = open(slave_path, O_RDWR);
  if (slave < 0)
    _exit(127);
  (void)ioctl(slave, TIOCSCTTY, 0);
  if (dup2(slave, STDIN_FILENO) < 0 || dup2(slave, STDOUT_FILENO) < 0 ||
      dup2(slave, STDERR_FILENO) < 0)
    _exit(127);
  if (slave > STDERR_FILENO)
    close(slave);
  close(master);

  if (run_as_root && geteuid() != 0) {
    static constexpr char kMessage[] =
        "root sessions require unrestricted host permission\r\n";
    (void)write(STDERR_FILENO, kMessage, sizeof(kMessage) - 1);
    _exit(126);
  }
  setenv("TERM", "xterm-256color", 1);
  setenv("COLORTERM", "truecolor", 1);
  if (kCodex) {
    // Only this fixed executable and MCP transport are exposed. Keep Codex's
    // normal interactive approval policy and its own account configuration.
    execl("/usr/bin/codex", "codex", "--no-alt-screen",
          "-c", "mcp_servers.onekvm.command=\"/usr/bin/onekvm-mcp-stdio\"",
          "-c", "mcp_servers.onekvm.args=[]", static_cast<char *>(nullptr));
    static constexpr char kMessage[] = "Cannot start Codex\r\n";
    (void)write(STDERR_FILENO, kMessage, sizeof(kMessage) - 1);
    _exit(127);
  }
  if (run_as_root) {
    // Let the system login stack establish a real root login session. Besides
    // selecting root's home and shell, login is responsible for the MOTD and
    // then starts the shell with login-shell semantics.
    execl("/usr/bin/login", "login", "-f", "root",
          static_cast<char *>(nullptr));
    static constexpr char kMessage[] = "cannot start root login\r\n";
    (void)write(STDERR_FILENO, kMessage, sizeof(kMessage) - 1);
    _exit(127);
  }
  if (!run_as_root && !DropToExtensionUser()) {
    static constexpr char kMessage[] =
        "cannot switch to onekvm-extension user\r\n";
    (void)write(STDERR_FILENO, kMessage, sizeof(kMessage) - 1);
    _exit(126);
  }

  const char *data_directory = std::getenv("ONEKVM_EXTENSION_DATA");
  if (data_directory == nullptr || *data_directory == '\0')
    data_directory = "/";
  if (chdir(data_directory) != 0)
    (void)chdir("/");
  setenv("HOME", data_directory, 1);
  setenv("USER", "onekvm-extension", 1);
  setenv("LOGNAME", "onekvm-extension", 1);
  setenv("SHELL", "/bin/sh", 1);
  setenv("PS1", "\\u@\\h:\\w\\$ ", 1);
  // The service account deliberately uses /sbin/nologin, so it cannot go
  // through login(1). A leading '-' still gives its interactive shell login
  // semantics and loads /etc/profile plus the extension data HOME profile.
  execl("/bin/sh", "-sh", "-i", static_cast<char *>(nullptr));
  _exit(127);
}

void StopShell(pid_t child) {
  if (child <= 0)
    return;
  (void)kill(-child, SIGHUP);
  bool reaped = false;
  for (int attempt = 0; attempt < 20; ++attempt) {
    int status = 0;
    const pid_t result = waitpid(child, &status, WNOHANG);
    if (result == child || (result < 0 && errno == ECHILD)) {
      reaped = true;
      break;
    }
    usleep(25000);
  }
  (void)kill(-child, SIGKILL);
  if (!reaped)
    (void)waitpid(child, nullptr, 0);
}

bool ServeSession(int client, int columns, int rows, bool run_as_root) {
  const int master = OpenPty(columns, rows);
  if (master < 0) {
    SendWsFrame(client, 1, "PTY unavailable\r\n", 17);
    return false;
  }
  const pid_t shell = SpawnShell(master, run_as_root);
  if (shell < 0) {
    close(master);
    SendWsFrame(client, 1, "Cannot start shell\r\n", 20);
    return false;
  }
  ApplyWinsize(master, columns, rows);
  while (g_running) {
    struct pollfd descriptors[2] = {
        {client, POLLIN, 0},
        {master, POLLIN, 0},
    };
    const int ready = poll(descriptors, 2, 1000);
    if (ready < 0) {
      if (errno == EINTR)
        continue;
      break;
    }
    if (descriptors[0].revents & (POLLERR | POLLHUP | POLLNVAL))
      break;
    if (descriptors[1].revents & (POLLERR | POLLNVAL))
      break;
    if (descriptors[0].revents & POLLIN) {
      std::uint8_t opcode = 0;
      std::string payload;
      if (!ReadWsFrame(client, opcode, payload))
        break;
      if (opcode == 8)
        break;
      if (opcode == 9) {
        if (!SendWsFrame(client, 10, payload.data(), payload.size()))
          break;
        continue;
      }
      if (opcode == 1 && !payload.empty() && payload.front() == '{') {
        ApplyWinsize(master,
                     JsonPositiveField(payload, "cols", columns, 400),
                     JsonPositiveField(payload, "rows", rows, 200));
        continue;
      }
      if ((opcode == 1 || opcode == 2) && !payload.empty() &&
          !WriteAll(master, payload.data(), payload.size()))
        break;
    }
    if (descriptors[1].revents & POLLIN) {
      char buffer[4096];
      const ssize_t count = read(master, buffer, sizeof(buffer));
      if (count <= 0)
        break;
      if (!SendWsFrame(client, 2, buffer, static_cast<std::size_t>(count)))
        break;
    }
    if (descriptors[1].revents & POLLHUP)
      break;
  }
  close(master);
  StopShell(shell);
  (void)SendWsFrame(client, 8, "", 0);
  return true;
}

bool Handshake(int client, int &columns, int &rows) {
  timeval timeout {5, 0};
  (void)setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &timeout,
                   sizeof(timeout));
  (void)setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &timeout,
                   sizeof(timeout));
  std::string request;
  request.reserve(1024);
  char buffer[512];
  while (request.size() < kMaxHttp &&
         request.find("\r\n\r\n") == std::string::npos) {
    const ssize_t count = read(client, buffer, sizeof(buffer));
    if (count < 0) {
      if (errno == EINTR)
        continue;
      return false;
    }
    if (count == 0)
      return false;
    request.append(buffer, static_cast<std::size_t>(count));
  }
  if (request.find("\r\n\r\n") == std::string::npos)
    return SendHttp(client, 400, "Bad Request", "truncated request\n"),
           false;
  if (request.compare(0, 4, "GET ") != 0)
    return SendHttp(client, 405, "Method Not Allowed", "GET only\n"), false;
  const std::size_t target_end = request.find(' ', 4);
  if (target_end == std::string::npos)
    return false;
  const std::string target = request.substr(4, target_end - 4);
  columns = ParsePositive(QueryValue(target, "cols"), 80, 400);
  rows = ParsePositive(QueryValue(target, "rows"), 24, 200);
  const std::string upgrade = HeaderValue(request, "Upgrade");
  const std::string key = HeaderValue(request, "Sec-WebSocket-Key");
  if (!HeaderEquals(upgrade, "websocket") || key.empty())
    return SendHttp(client, 426, "Upgrade Required",
                    "websocket required\n"),
           false;
  const std::string accept_source = key + kWsMagic;
  std::uint8_t digest[20];
  Sha1(reinterpret_cast<const std::uint8_t *>(accept_source.data()),
       accept_source.size(), digest);
  const std::string accept = Base64(digest, sizeof(digest));
  char response[256];
  const int count = std::snprintf(
      response, sizeof(response),
      "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\n"
      "Connection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n",
      accept.c_str());
  if (count < 0 || static_cast<std::size_t>(count) >= sizeof(response))
    return false;
  timeout.tv_sec = 30;
  (void)setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &timeout,
                   sizeof(timeout));
  return WriteAll(client, response, static_cast<std::size_t>(count));
}

std::string SocketPath() {
  const char *directory = std::getenv("ONEKVM_EXTENSION_SOCKET");
  if (directory == nullptr || *directory == '\0')
    return {};
  return std::string(directory) + "/" + kSocketName;
}

int ListenSocket(const std::string &path) {
  (void)unlink(path.c_str());
  const int descriptor = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
  if (descriptor < 0)
    return -1;
  sockaddr_un address {};
  address.sun_family = AF_UNIX;
  if (path.size() >= sizeof(address.sun_path)) {
    close(descriptor);
    return -1;
  }
  std::memcpy(address.sun_path, path.c_str(), path.size() + 1);
  if (bind(descriptor, reinterpret_cast<sockaddr *>(&address),
           sizeof(address)) != 0 ||
      listen(descriptor, kMaxSessions) != 0) {
    close(descriptor);
    return -1;
  }
  (void)chmod(path.c_str(), 0660);
  return descriptor;
}

int ReapSessions() {
  int reaped = 0;
  while (waitpid(-1, nullptr, WNOHANG) > 0)
    ++reaped;
  return reaped;
}

int RunServer() {
  const std::string path = SocketPath();
  if (path.empty()) {
    std::cerr << "ONEKVM_EXTENSION_SOCKET is not set\n";
    return 1;
  }
  const bool run_as_root = !kCodex && [] {
    const char *value = std::getenv("ONEKVM_TERMINAL_RUN_AS_ROOT");
    return value != nullptr && std::string_view(value) == "1";
  }();
  struct sigaction action {};
  action.sa_handler = OnStop;
  sigemptyset(&action.sa_mask);
  (void)sigaction(SIGTERM, &action, nullptr);
  (void)sigaction(SIGINT, &action, nullptr);
  signal(SIGPIPE, SIG_IGN);
  const int listener = ListenSocket(path);
  if (listener < 0) {
    std::cerr << "cannot listen on " << path << ": " << std::strerror(errno)
              << '\n';
    return 1;
  }
  if (kCodex && !DropToCodex(path)) {
    std::cerr << "cannot initialize the codex account\n";
    close(listener);
    (void)unlink(path.c_str());
    return 1;
  }
  int sessions = 0;
  while (g_running) {
    sessions = std::max(0, sessions - ReapSessions());
    struct pollfd descriptor {listener, POLLIN, 0};
    const int ready = poll(&descriptor, 1, 1000);
    if (ready < 0) {
      if (errno == EINTR)
        continue;
      break;
    }
    if (ready == 0)
      continue;
    const int client = accept4(listener, nullptr, nullptr, SOCK_CLOEXEC);
    if (client < 0)
      continue;
    if (sessions >= kMaxSessions) {
      if (kCodex) {
        int columns = 80, rows = 24;
        if (Handshake(client, columns, rows)) {
          // 1013 lets the UI distinguish an occupied device from a lost link.
          static constexpr char kBusy[] = "\x03\xf5" "Codex is already open";
          (void)SendWsFrame(client, 8, kBusy, sizeof(kBusy) - 1);
        }
      } else {
        (void)SendHttp(client, 503, "Service Unavailable",
                       "too many terminal sessions\n");
      }
      close(client);
      continue;
    }
    const pid_t session = fork();
    if (session < 0) {
      (void)SendHttp(client, 503, "Service Unavailable",
                     "cannot start terminal session\n");
      close(client);
      continue;
    }
    if (session == 0) {
      close(listener);
      int columns = 80;
      int rows = 24;
      const bool upgraded = Handshake(client, columns, rows);
      const int status =
          upgraded && ServeSession(client, columns, rows, run_as_root) ? 0 : 1;
      close(client);
      _exit(status);
    }
    ++sessions;
    close(client);
  }
  close(listener);
  (void)unlink(path.c_str());
  while (ReapSessions() > 0) {
  }
  return 0;
}

int Health() {
  const std::string path = SocketPath();
  if (path.empty())
    return 1;
  const int descriptor = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
  if (descriptor < 0)
    return 1;
  sockaddr_un address {};
  address.sun_family = AF_UNIX;
  if (path.size() >= sizeof(address.sun_path)) {
    close(descriptor);
    return 1;
  }
  std::memcpy(address.sun_path, path.c_str(), path.size() + 1);
  const bool ready =
      connect(descriptor, reinterpret_cast<sockaddr *>(&address),
              sizeof(address)) == 0;
  close(descriptor);
  return ready ? 0 : 1;
}

} // namespace

int main(int argc, char **argv) {
  if (argc == 2 && std::string_view(argv[1]) == "--controller")
    return Controller();
  if (argc == 2 && std::string_view(argv[1]) == "--serve")
    return RunServer();
  if (argc == 2 && std::string_view(argv[1]) == "--health")
    return Health();
  std::cerr << "usage: onekvm-terminal [--controller|--serve|--health]\n";
  return 2;
}
