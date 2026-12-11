#include <json-c/json.h>
#include "change_watch.hpp"

#include <arpa/inet.h>
#include <fcntl.h>
#include <grp.h>
#include <poll.h>
#include <pwd.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/vfs.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;

namespace {

constexpr const char *kSocket = "/run/onekvm/samba/control.sock";
constexpr const char *kData = "/data/onekvm/samba";
constexpr const char *kConfig = "/data/onekvm/samba/config.json";
constexpr const char *kSmbConfig = "/run/onekvm/samba/smb.conf";
constexpr const char *kAdminSmbConfig = "/run/onekvm/samba/admin.conf";
constexpr const char *kPrivate = "/data/onekvm/samba/private";
constexpr const char *kRuntimePrivate = "/run/onekvm/samba/private";
constexpr const char *kExtensionState = "/etc/onekvm/extensions/samba.json";
constexpr const char *kExtensionData = "/data/onekvm/app-data/samba";
constexpr const char *kGatewayRoot = "/data/onekvm/app-data/samba/gateways";
constexpr const char *kDirectoryOutput =
    "/data/onekvm/app-data/samba/directories-output.json";
constexpr const char *kCredentialRoot = "/data/onekvm/samba/credentials";
constexpr const char *kStorage = "/mnt/storage";
constexpr const char *kSambaGroup = "onekvm-samba";
constexpr const char *kExtensionGroup = "onekvm-extension";
// The extension host derives the account name from the manifest ID "samba".
constexpr const char *kDedicatedUser = "okv-fe0e5c1142d79e16964a2626075";
constexpr const char *kSmbUnit = "onekvm-samba-smbd.service";
constexpr const char *kSmbPid = "/run/onekvm/samba/smbd.pid";
constexpr std::size_t kMaxMessage = 1U << 20;

volatile sig_atomic_t stopping = 0;

struct Share {
  std::string id;
  std::string name;
  std::string path;
  bool builtin = false;
  bool enabled = true;
  bool read_only = false;
};

struct Gateway {
  std::string id;
  std::string name;
  std::string remote;
  std::string username;
  std::string password;
  std::string domain;
  bool enabled = true;
  bool read_only = true;
  bool virtual_media = false;
  std::string last_error;
  std::chrono::steady_clock::time_point retry_after{};
};

struct Config {
  bool service_enabled = false;
  std::string workgroup = "WORKGROUP";
  std::vector<Share> shares;
  std::vector<std::string> users;
  std::vector<Gateway> gateways;
};

const std::vector<Share> &BuiltinShares() {
  static const std::vector<Share> shares = {
      {"user-data", "User Data", "/mnt/storage", true, false, false},
      {"virtual-media", "Virtual Media",
       "/mnt/storage/onekvm/virtual-media", true, true, false},
      {"shared-files", "Shared Files", "/mnt/storage/shared", true, true,
       false},
  };
  return shares;
}

void OnSignal(int) { stopping = 1; }

std::string Lower(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return value;
}

bool GetString(json_object *root, const char *key, std::string &value) {
  json_object *item = nullptr;
  if (!json_object_object_get_ex(root, key, &item) ||
      !json_object_is_type(item, json_type_string))
    return false;
  value = json_object_get_string(item);
  return true;
}

bool GetBool(json_object *root, const char *key, bool &value) {
  json_object *item = nullptr;
  if (!json_object_object_get_ex(root, key, &item) ||
      !json_object_is_type(item, json_type_boolean))
    return false;
  value = json_object_get_boolean(item) != 0;
  return true;
}

bool ValidUsername(const std::string &value) {
  if (value.empty() || value.size() > 31 ||
      !std::islower(static_cast<unsigned char>(value.front())))
    return false;
  return std::all_of(value.begin(), value.end(), [](unsigned char c) {
    return std::islower(c) || std::isdigit(c) || c == '_' || c == '-' ||
           c == '.';
  });
}

bool ValidShareName(const std::string &value) {
  if (value.empty() || value.size() > 64 || value.front() == '.' ||
      Lower(value) == "global" || Lower(value) == "homes" ||
      Lower(value) == "printers")
    return false;
  return std::all_of(value.begin(), value.end(), [](unsigned char c) {
    return std::isalnum(c) || c == ' ' || c == '_' || c == '-' || c == '.';
  });
}

bool ValidGatewayName(const std::string &value) {
  return !value.empty() && value.size() <= 64 &&
         std::all_of(value.begin(), value.end(), [](unsigned char c) {
           return c >= 0x20 && c != 0x7f;
         });
}

bool ValidCredential(const std::string &value, bool allow_empty = false) {
  return (allow_empty || !value.empty()) && value.size() <= 256 &&
         value.find('\n') == std::string::npos &&
         value.find('\r') == std::string::npos &&
         value.find('\0') == std::string::npos;
}

bool ValidRemote(const std::string &value) {
  if (value.size() < 5 || value.size() > 512 || value.rfind("//", 0) != 0 ||
      value.find('\\') != std::string::npos)
    return false;
  const std::size_t slash = value.find('/', 2);
  if (slash == std::string::npos || slash == 2 || slash + 1 == value.size() ||
      value.find('/', slash + 1) != std::string::npos)
    return false;
  return std::all_of(value.begin() + 2, value.end(), [](unsigned char c) {
    return c >= 0x20 && c != 0x7f;
  });
}

bool ValidGatewayID(const std::string &value) {
  if (value.rfind("gateway-", 0) != 0 || value.size() != 24)
    return false;
  return std::all_of(value.begin() + 8, value.end(), [](unsigned char c) {
    return std::isdigit(c) || (c >= 'a' && c <= 'f');
  });
}

bool InsideStorage(const fs::path &path) {
  const std::string raw = path.string();
  if (raw.find('\n') != std::string::npos || raw.find('\r') != std::string::npos ||
      raw.find('\0') != std::string::npos)
    return false;
  std::error_code error;
  const fs::path root = fs::weakly_canonical(kStorage, error);
  if (error)
    return false;
  const fs::path resolved = fs::weakly_canonical(path, error);
  if (error || !fs::is_directory(resolved, error) || error)
    return false;
  auto root_it = root.begin();
  auto path_it = resolved.begin();
  for (; root_it != root.end(); ++root_it, ++path_it) {
    if (path_it == resolved.end() || *root_it != *path_it)
      return false;
  }
  return true;
}

fs::path CredentialPath(const Gateway &gateway) {
  return fs::path(kCredentialRoot) / gateway.id;
}

bool ReadCredentialPassword(const Gateway &gateway, std::string &password) {
  struct stat status {};
  const fs::path path = CredentialPath(gateway);
  if (lstat(path.c_str(), &status) != 0 || !S_ISREG(status.st_mode) ||
      status.st_size < 0 || status.st_size > 4096)
    return false;
  std::ifstream input(path, std::ios::binary);
  std::string line;
  while (std::getline(input, line)) {
    if (!line.empty() && line.back() == '\r')
      line.pop_back();
    if (line.rfind("password=", 0) == 0) {
      password = line.substr(std::strlen("password="));
      return ValidCredential(password);
    }
  }
  return false;
}

bool Run(const std::vector<std::string> &arguments,
         const std::string &input = {}) {
  if (arguments.empty())
    return false;
  int pipefd[2] = {-1, -1};
  if (!input.empty() && pipe2(pipefd, O_CLOEXEC) != 0)
    return false;
  const pid_t child = fork();
  if (child == 0) {
    if (!input.empty()) {
      dup2(pipefd[0], STDIN_FILENO);
      close(pipefd[0]);
      close(pipefd[1]);
    }
    std::vector<char *> values;
    for (const std::string &argument : arguments)
      values.push_back(const_cast<char *>(argument.c_str()));
    values.push_back(nullptr);
    execv(values.front(), values.data());
    _exit(127);
  }
  if (child < 0) {
    if (!input.empty()) {
      close(pipefd[0]);
      close(pipefd[1]);
    }
    return false;
  }
  if (!input.empty()) {
    close(pipefd[0]);
    std::size_t offset = 0;
    while (offset < input.size()) {
      const ssize_t count =
          write(pipefd[1], input.data() + offset, input.size() - offset);
      if (count < 0 && errno == EINTR)
        continue;
      if (count <= 0)
        break;
      offset += static_cast<std::size_t>(count);
    }
    close(pipefd[1]);
  }
  int status = 0;
  while (waitpid(child, &status, 0) < 0 && errno == EINTR) {}
  return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

bool SmbdActive() {
  std::ifstream input(kSmbPid);
  long raw_pid = 0;
  input >> raw_pid;
  if (!input || raw_pid <= 1 || raw_pid > std::numeric_limits<pid_t>::max())
    return false;
  const pid_t pid = static_cast<pid_t>(raw_pid);
  if (kill(pid, 0) != 0 && errno != EPERM)
    return false;
  std::ifstream comm("/proc/" + std::to_string(pid) + "/comm");
  std::string name;
  std::getline(comm, name);
  return name == "smbd";
}

bool ExtensionEnabled() {
  std::ifstream input(kExtensionState);
  if (!input)
    return false;
  const std::string data{std::istreambuf_iterator<char>(input), {}};
  json_object *root = json_tokener_parse(data.c_str());
  bool enabled = false;
  if (root != nullptr) {
    json_object *item = nullptr;
    enabled = json_object_object_get_ex(root, "enabled", &item) &&
              json_object_is_type(item, json_type_boolean) &&
              json_object_get_boolean(item);
    json_object_put(root);
  }
  return enabled;
}

void MergeBuiltins(Config &config) {
  std::vector<Share> merged;
  for (const Share &fallback : BuiltinShares()) {
    Share value = fallback;
    const auto found = std::find_if(config.shares.begin(), config.shares.end(),
                                    [&](const Share &candidate) {
                                      return candidate.id == fallback.id;
                                    });
    if (found != config.shares.end()) {
      value.enabled = found->enabled;
      value.read_only = found->read_only;
    }
    merged.push_back(value);
  }
  for (const Share &share : config.shares) {
    if (!share.builtin && share.id.rfind("custom-", 0) == 0 &&
        ValidShareName(share.name) && InsideStorage(share.path))
      merged.push_back(share);
  }
  config.shares = std::move(merged);
}

bool LoadConfig(Config &config) {
  std::ifstream input(kConfig);
  if (!input) {
    MergeBuiltins(config);
    return true;
  }
  const std::string data{std::istreambuf_iterator<char>(input), {}};
  json_object *root = json_tokener_parse(data.c_str());
  if (root == nullptr || !json_object_is_type(root, json_type_object)) {
    if (root != nullptr)
      json_object_put(root);
    return false;
  }
  GetBool(root, "service_enabled", config.service_enabled);
  GetString(root, "workgroup", config.workgroup);
  json_object *shares = nullptr;
  if (json_object_object_get_ex(root, "shares", &shares) &&
      json_object_is_type(shares, json_type_array)) {
    for (std::size_t i = 0; i < json_object_array_length(shares); ++i) {
      json_object *item = json_object_array_get_idx(shares, i);
      Share share;
      if (json_object_is_type(item, json_type_object) &&
          GetString(item, "id", share.id) && GetString(item, "name", share.name) &&
          GetString(item, "path", share.path) &&
          GetBool(item, "builtin", share.builtin) &&
          GetBool(item, "enabled", share.enabled) &&
          GetBool(item, "read_only", share.read_only))
        config.shares.push_back(std::move(share));
    }
  }
  json_object *users = nullptr;
  if (json_object_object_get_ex(root, "users", &users) &&
      json_object_is_type(users, json_type_array)) {
    for (std::size_t i = 0; i < json_object_array_length(users); ++i) {
      json_object *item = json_object_array_get_idx(users, i);
      if (json_object_is_type(item, json_type_string)) {
        std::string user = json_object_get_string(item);
        if (ValidUsername(user))
          config.users.push_back(std::move(user));
      }
    }
  }
  json_object *gateways = nullptr;
  if (json_object_object_get_ex(root, "gateways", &gateways) &&
      json_object_is_type(gateways, json_type_array)) {
    for (std::size_t i = 0; i < json_object_array_length(gateways); ++i) {
      json_object *item = json_object_array_get_idx(gateways, i);
      Gateway gateway;
      if (!json_object_is_type(item, json_type_object) ||
          !GetString(item, "id", gateway.id) ||
          !GetString(item, "name", gateway.name) ||
          !GetString(item, "remote", gateway.remote) ||
          !GetString(item, "username", gateway.username) ||
          !GetBool(item, "enabled", gateway.enabled) ||
          !GetBool(item, "read_only", gateway.read_only) ||
          !GetBool(item, "virtual_media", gateway.virtual_media))
        continue;
      GetString(item, "domain", gateway.domain);
      // Migrate the early development format, which kept this value in JSON.
      // New configurations only keep it in the root-only mount credential file.
      if (!GetString(item, "password", gateway.password))
        ReadCredentialPassword(gateway, gateway.password);
      if (ValidGatewayID(gateway.id) && ValidGatewayName(gateway.name) &&
          ValidRemote(gateway.remote) && ValidCredential(gateway.username) &&
          ValidCredential(gateway.password, true) &&
          ValidCredential(gateway.domain, true))
        config.gateways.push_back(std::move(gateway));
    }
  }
  json_object_put(root);
  MergeBuiltins(config);
  return true;
}

json_object *ConfigJSON(const Config &config) {
  json_object *root = json_object_new_object();
  json_object_object_add(root, "service_enabled",
                         json_object_new_boolean(config.service_enabled));
  json_object_object_add(root, "workgroup",
                         json_object_new_string(config.workgroup.c_str()));
  json_object *shares = json_object_new_array();
  for (const Share &share : config.shares) {
    json_object *item = json_object_new_object();
    json_object_object_add(item, "id", json_object_new_string(share.id.c_str()));
    json_object_object_add(item, "name",
                           json_object_new_string(share.name.c_str()));
    json_object_object_add(item, "path",
                           json_object_new_string(share.path.c_str()));
    json_object_object_add(item, "builtin",
                           json_object_new_boolean(share.builtin));
    json_object_object_add(item, "enabled",
                           json_object_new_boolean(share.enabled));
    json_object_object_add(item, "read_only",
                           json_object_new_boolean(share.read_only));
    json_object_array_add(shares, item);
  }
  json_object_object_add(root, "shares", shares);
  json_object *users = json_object_new_array();
  for (const std::string &user : config.users)
    json_object_array_add(users, json_object_new_string(user.c_str()));
  json_object_object_add(root, "users", users);
  json_object *gateways = json_object_new_array();
  for (const Gateway &gateway : config.gateways) {
    json_object *item = json_object_new_object();
    json_object_object_add(item, "id", json_object_new_string(gateway.id.c_str()));
    json_object_object_add(item, "name",
                           json_object_new_string(gateway.name.c_str()));
    json_object_object_add(item, "remote",
                           json_object_new_string(gateway.remote.c_str()));
    json_object_object_add(item, "username",
                           json_object_new_string(gateway.username.c_str()));
    json_object_object_add(item, "domain",
                           json_object_new_string(gateway.domain.c_str()));
    json_object_object_add(item, "enabled",
                           json_object_new_boolean(gateway.enabled));
    json_object_object_add(item, "read_only",
                           json_object_new_boolean(gateway.read_only));
    json_object_object_add(item, "virtual_media",
                           json_object_new_boolean(gateway.virtual_media));
    json_object_array_add(gateways, item);
  }
  json_object_object_add(root, "gateways", gateways);
  return root;
}

bool AtomicWrite(const fs::path &path, const std::string &data, mode_t mode) {
  const fs::path temporary = path.string() + ".tmp";
  int fd = open(temporary.c_str(),
                O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, mode);
  if (fd < 0 && errno == EEXIST) {
    unlink(temporary.c_str());
    fd = open(temporary.c_str(),
              O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, mode);
  }
  if (fd < 0)
    return false;
  if (fchmod(fd, mode) != 0) {
    close(fd);
    unlink(temporary.c_str());
    return false;
  }
  std::size_t offset = 0;
  while (offset < data.size()) {
    const ssize_t count = write(fd, data.data() + offset, data.size() - offset);
    if (count < 0 && errno == EINTR)
      continue;
    if (count <= 0) {
      close(fd);
      unlink(temporary.c_str());
      return false;
    }
    offset += static_cast<std::size_t>(count);
  }
  const bool synced = fsync(fd) == 0;
  const bool closed = close(fd) == 0;
  const bool okay = synced && closed &&
                    rename(temporary.c_str(), path.c_str()) == 0;
  if (!okay)
    unlink(temporary.c_str());
  return okay;
}

bool AtomicWriteIfChanged(const fs::path &path, const std::string &data,
                          mode_t mode) {
  std::ifstream input(path, std::ios::binary);
  if (input) {
    const std::string current{std::istreambuf_iterator<char>(input), {}};
    if (current == data)
      return true;
  }
  return AtomicWrite(path, data, mode);
}

std::string ConfigText(const Config &config) {
  json_object *root = ConfigJSON(config);
  const std::string data =
      json_object_to_json_string_ext(root, JSON_C_TO_STRING_PRETTY) +
      std::string("\n");
  json_object_put(root);
  return data;
}

bool SaveConfig(const Config &config) {
  return AtomicWrite(kConfig, ConfigText(config), 0600);
}

std::string MountInfoDecode(const std::string &value) {
  std::string output;
  for (std::size_t i = 0; i < value.size(); ++i) {
    if (value[i] == '\\' && i + 3 < value.size() &&
        std::isdigit(static_cast<unsigned char>(value[i + 1])) &&
        std::isdigit(static_cast<unsigned char>(value[i + 2])) &&
        std::isdigit(static_cast<unsigned char>(value[i + 3]))) {
      const int decoded = (value[i + 1] - '0') * 64 +
                          (value[i + 2] - '0') * 8 + value[i + 3] - '0';
      output.push_back(static_cast<char>(decoded));
      i += 3;
    } else {
      output.push_back(value[i]);
    }
  }
  return output;
}

bool GatewayMounted(const Gateway &gateway) {
  // systemd-mount asks PID 1 to create a host-namespace mount. The manager is
  // sandboxed in its own (slave) mount namespace, so use PID 1's view as the
  // source of truth instead of depending on propagation timing here.
  std::ifstream input("/proc/1/mountinfo");
  std::string line;
  const std::string expected = (fs::path(kGatewayRoot) / gateway.id).string();
  while (std::getline(input, line)) {
    std::istringstream fields(line);
    std::vector<std::string> values{std::istream_iterator<std::string>{fields},
                                    std::istream_iterator<std::string>{}};
    const auto separator = std::find(values.begin(), values.end(), "-");
    if (values.size() > 6 && separator != values.end() &&
        separator + 2 < values.end() && MountInfoDecode(values[4]) == expected &&
        separator[1] == "cifs")
      return true;
  }
  return false;
}

bool CifsAvailable() {
  if (access("/sbin/mount.cifs", X_OK) != 0 &&
      access("/usr/sbin/mount.cifs", X_OK) != 0)
    return false;
  if (access("/usr/bin/systemd-mount", X_OK) != 0)
    return false;
  std::ifstream input("/proc/filesystems");
  std::string line;
  while (std::getline(input, line)) {
    const std::size_t split = line.find_last_of(" \t");
    if (line.substr(split == std::string::npos ? 0 : split + 1) == "cifs")
      return true;
  }
  for (const char *modprobe : {"/sbin/modprobe", "/usr/sbin/modprobe"}) {
    if (access(modprobe, X_OK) == 0 && Run({modprobe, "-n", "-q", "cifs"}))
      return true;
  }
  return false;
}

bool WriteCredential(const Gateway &gateway) {
  std::string contents = "username=" + gateway.username + "\npassword=" +
                         gateway.password + "\n";
  if (!gateway.domain.empty())
    contents += "domain=" + gateway.domain + "\n";
  return AtomicWrite(CredentialPath(gateway), contents, 0600);
}

bool SaveGatewayCredentials(const Config &config) {
  return std::all_of(config.gateways.begin(), config.gateways.end(),
                     [](const Gateway &gateway) {
                       return gateway.password.empty() || WriteCredential(gateway);
                     });
}

bool UnmountGateway(Gateway &gateway) {
  if (!GatewayMounted(gateway))
    return true;
  if (!Run({"/usr/bin/systemd-mount", "--umount", "--no-ask-password",
            "--quiet", (fs::path(kGatewayRoot) / gateway.id).string()})) {
    gateway.last_error = "Could not unmount the remote share";
    return false;
  }
  return true;
}

bool MountGateway(Gateway &gateway) {
  if (GatewayMounted(gateway)) {
    gateway.retry_after = {};
    gateway.last_error.clear();
    return true;
  }
  if (std::chrono::steady_clock::now() < gateway.retry_after)
    return false;
  if (gateway.password.empty()) {
    gateway.last_error = "Remote share credentials are not configured";
    gateway.retry_after = std::chrono::steady_clock::now() +
                          std::chrono::seconds(60);
    return false;
  }
  if (!CifsAvailable()) {
    gateway.last_error = "CIFS support is unavailable in this system image";
    gateway.retry_after = std::chrono::steady_clock::now() +
                          std::chrono::seconds(60);
    return false;
  }
  std::error_code error;
  const fs::path target = fs::path(kGatewayRoot) / gateway.id;
  fs::create_directories(target, error);
  const fs::file_status target_status = fs::symlink_status(target, error);
  if (error || !fs::is_directory(target_status) || fs::is_symlink(target_status) ||
      !WriteCredential(gateway)) {
    gateway.last_error = "Could not prepare the remote share credentials";
    gateway.retry_after = std::chrono::steady_clock::now() +
                          std::chrono::seconds(30);
    return false;
  }
  std::string options = "credentials=" + CredentialPath(gateway).string() +
                        ",nosuid,nodev,noexec,iocharset=utf8,vers=3.0," +
                        (gateway.read_only ? "ro" : "rw");
  if (!Run({"/usr/bin/systemd-mount", "--no-ask-password", "--quiet",
            "--collect", "--canonicalize=no", "--type=cifs",
            "--property=TimeoutSec=30s", "--options=" + options,
            gateway.remote, target.string()})) {
    gateway.last_error = "Could not mount the remote Samba share";
    gateway.retry_after = std::chrono::steady_clock::now() +
                          std::chrono::seconds(30);
    return false;
  }
  gateway.last_error.clear();
  gateway.retry_after = {};
  return true;
}

bool WriteDirectoryOutput(const Config &config, bool extension_enabled) {
  json_object *root = json_object_new_object();
  json_object *directories = json_object_new_array();
  if (extension_enabled) {
    for (const Gateway &gateway : config.gateways) {
      if (!gateway.enabled || !gateway.virtual_media ||
          !GatewayMounted(gateway))
        continue;
      json_object *item = json_object_new_object();
      json_object_object_add(item, "id",
                             json_object_new_string(gateway.id.c_str()));
      json_object_object_add(item, "name",
                             json_object_new_string(gateway.name.c_str()));
      json_object_object_add(item, "kind",
                             json_object_new_string("virtual-media"));
      json_object_object_add(item, "role", json_object_new_string("gateway"));
      const std::string relative = "gateways/" + gateway.id;
      json_object_object_add(item, "path",
                             json_object_new_string(relative.c_str()));
      json_object_object_add(item, "location", json_object_new_string("data"));
      json_object_object_add(item, "writable", json_object_new_boolean(false));
      json_object_array_add(directories, item);
    }
  }
  json_object_object_add(root, "directories", directories);
  const std::string output =
      json_object_to_json_string_ext(root, JSON_C_TO_STRING_PRETTY) +
      std::string("\n");
  json_object_put(root);
  return AtomicWriteIfChanged(kDirectoryOutput, output, 0640);
}

bool ReconcileGateways(Config &config) {
  const bool extension_enabled = ExtensionEnabled();
  for (Gateway &gateway : config.gateways) {
    if (extension_enabled && gateway.enabled) {
      MountGateway(gateway);
    } else if (!UnmountGateway(gateway)) {
      continue;
    } else {
      gateway.last_error.clear();
    }
  }
  return WriteDirectoryOutput(config, extension_enabled);
}

bool EnsureUnixUser(const std::string &name) {
  if (getpwnam(name.c_str()) != nullptr)
    return true;
  return Run({"/usr/sbin/useradd", "-M", "-l", "-d", kStorage, "-s",
              "/sbin/nologin", "-g", kSambaGroup, name});
}

bool SetSambaPassword(const std::string &name, const std::string &password,
                      bool add) {
  const std::string input = password + "\n" + password + "\n";
  std::vector<std::string> args = {"/usr/bin/smbpasswd", "-c", kAdminSmbConfig,
                                   "-s"};
  if (add)
    args.push_back("-a");
  args.push_back(name);
  return Run(args, input);
}

bool DeleteUnixUser(const std::string &name) {
  if (getpwnam(name.c_str()) == nullptr)
    return true;
  return Run({"/usr/sbin/userdel", name});
}

bool WriteSmbConfig(const Config &config, const char *path, const char *private_dir) {
  std::string output =
      "[global]\n"
      "server role = standalone server\n"
      "security = user\n"
      "map to guest = never\n"
      "restrict anonymous = 2\n"
      "server min protocol = SMB2_02\n"
      "server max protocol = SMB3\n"
      "smb ports = 445\n"
      "disable netbios = yes\n"
      "load printers = no\n"
      "printing = bsd\n"
      "printcap name = /dev/null\n"
      "unix password sync = no\n"
      "pam password change = no\n"
      "passdb backend = tdbsam:" + std::string(private_dir) + "/passdb.tdb\n"
      "private dir = " + private_dir + "\n" +
      "state directory = /run/onekvm/samba/state\n"
      "cache directory = /run/onekvm/samba/cache\n"
      "lock directory = /run/onekvm/samba/lock\n"
      "pid directory = /run/onekvm/samba\n"
      "ncalrpc dir = /run/onekvm/samba/ncalrpc\n"
      "log file = /run/onekvm/samba/log/log.%m\n"
      "max log size = 1024\n"
      "logging = file\n"
      "workgroup = " + config.workgroup + "\n\n";
  for (const Share &share : config.shares) {
    if (!share.enabled)
      continue;
    output += "[" + share.name + "]\n";
    output += "path = " + share.path + "\n";
    output += "browseable = yes\n guest ok = no\n valid users = @" +
              std::string(kSambaGroup) + "\n";
    output += std::string("read only = ") + (share.read_only ? "yes\n" : "no\n");
    output += "force user = root\n force group = root\n";
    output += "create mask = 0664\n directory mask = 0775\n";
    output += "follow symlinks = yes\n wide links = no\n\n";
  }
  return AtomicWriteIfChanged(path, output, 0600);
}

bool UpdateSmbWriteDependency(const Config &config) {
  struct stat userdata {};
  struct statfs filesystem {};
  constexpr long f2fs_magic = 0xF2F52010;
  const bool managed_storage = stat(kStorage, &userdata) == 0 &&
      statfs(kStorage, &filesystem) == 0 &&
      static_cast<unsigned long>(filesystem.f_type) == f2fs_magic;
  const bool needs_lease = managed_storage &&
      std::any_of(config.shares.begin(), config.shares.end(), [&](const Share &share) {
        struct stat target {};
        return share.enabled && !share.read_only &&
               stat(share.path.c_str(), &target) == 0 && target.st_dev == userdata.st_dev;
      });
  const fs::path directory = "/run/systemd/system/onekvm-samba-smbd.service.d";
  const fs::path path = directory / "30-userdata-write.conf";
  std::error_code error;
  if (fs::exists(path, error) == needs_lease && !error)
    return true;
  if (needs_lease) {
    fs::create_directories(directory, error);
    if (error || !AtomicWrite(path,
        "[Unit]\nBindsTo=onekvm-userdata-runtime@samba.service\n"
        "After=onekvm-userdata-runtime@samba.service\n", 0644))
      return false;
  } else {
    // Drain the writer before dropping its dependency. Reloading the unit
    // graph alone does not stop a lease acquired by the previous start.
    if (!Run({"/bin/systemctl", "stop", kSmbUnit,
              "onekvm-userdata-runtime@samba.service"}) ||
        !fs::remove(path, error) || error)
      return false;
  }
  return Run({"/bin/systemctl", "daemon-reload"});
}

bool PrepareServingDatabases() {
  std::error_code error;
  fs::create_directory(kRuntimePrivate, error);
  if (error || chmod(kRuntimePrivate, 0700) != 0)
    return false;
  // The manager serializes account changes. smbd only opens the runtime
  // copies, and is stopped before they are replaced.
  for (const char *name : {"secrets.tdb", "passdb.tdb"}) {
    const fs::path source = fs::path(kPrivate) / name;
    std::ifstream input(source, std::ios::binary);
    if (!input)
      return false;
    const std::string bytes{std::istreambuf_iterator<char>(input), {}};
    if (input.bad() || bytes.empty() ||
        !AtomicWrite(fs::path(kRuntimePrivate) / name, bytes, 0600))
      return false;
  }
  return true;
}

bool Reconcile(Config &config, bool reconcile_gateways = true) {
  for (const Share &share : config.shares) {
    if (!share.builtin || !share.enabled)
      continue;
    std::error_code error;
    fs::create_directories(share.path, error);
    if (error)
      return false;
  }
  if (!WriteSmbConfig(config, kAdminSmbConfig, kPrivate) ||
      (reconcile_gateways ? !ReconcileGateways(config)
                          : !WriteDirectoryOutput(config, ExtensionEnabled())))
    return false;
  const bool wanted = ExtensionEnabled() && config.service_enabled &&
                      !config.users.empty() &&
                      std::any_of(config.shares.begin(), config.shares.end(),
                                  [](const Share &share) { return share.enabled; });
  if (wanted) {
    if (!Run({"/bin/systemctl", "stop", kSmbUnit}) ||
        !PrepareServingDatabases() ||
        !WriteSmbConfig(config, kSmbConfig, kRuntimePrivate) ||
        !UpdateSmbWriteDependency(config))
      return false;
    return Run({"/bin/systemctl", "start", kSmbUnit});
  }
  return Run({"/bin/systemctl", "stop", kSmbUnit});
}

json_object *StatusJSON(const Config &config) {
  json_object *root = ConfigJSON(config);
  json_object_object_add(root, "running", json_object_new_boolean(SmbdActive()));
  json_object_object_add(root, "extension_enabled",
                         json_object_new_boolean(ExtensionEnabled()));
  json_object_object_add(root, "gateway_available",
                         json_object_new_boolean(CifsAvailable()));
  json_object *gateways = nullptr;
  if (json_object_object_get_ex(root, "gateways", &gateways)) {
    for (std::size_t i = 0; i < config.gateways.size(); ++i) {
      json_object *item = json_object_array_get_idx(gateways, i);
      const Gateway &gateway = config.gateways[i];
      const bool mounted = GatewayMounted(gateway);
      json_object_object_add(item, "mounted", json_object_new_boolean(mounted));
      const std::string mount_path =
          mounted ? (fs::path(kGatewayRoot) / gateway.id).string() : "";
      json_object_object_add(item, "mount_path",
                             json_object_new_string(mount_path.c_str()));
      json_object_object_add(item, "error",
                             json_object_new_string(gateway.last_error.c_str()));
      json_object_object_add(item, "password_configured",
                             json_object_new_boolean(!gateway.password.empty()));
    }
  }
  return root;
}

std::string Error(const std::string &message) {
  json_object *root = json_object_new_object();
  json_object_object_add(root, "error", json_object_new_string(message.c_str()));
  const std::string output =
      json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
  json_object_put(root);
  return output;
}

std::string Success(json_object *value) {
  const std::string output =
      json_object_to_json_string_ext(value, JSON_C_TO_STRING_PLAIN);
  json_object_put(value);
  return output;
}

std::string NewShareID() {
  std::random_device random;
  char value[32];
  std::snprintf(value, sizeof(value), "custom-%08x%08x", random(), random());
  return value;
}

std::string NewGatewayID() {
  std::random_device random;
  char value[32];
  std::snprintf(value, sizeof(value), "gateway-%08x%08x", random(), random());
  return value;
}

std::string Handle(json_object *request, Config &config) {
  std::string action;
  if (!GetString(request, "action", action))
    return Error("missing action");
  if (action == "status" || action == "shares" || action == "users" ||
      action == "gateways") {
    WriteDirectoryOutput(config, ExtensionEnabled());
    return Success(StatusJSON(config));
  }

  bool changed = false;
  bool gateway_changed = false;
  if (action == "service_set") {
    bool enabled = false;
    if (!GetBool(request, "enabled", enabled))
      return Error("enabled must be boolean");
    config.service_enabled = enabled;
    changed = true;
  } else if (action == "workgroup_set") {
    std::string workgroup;
    if (!GetString(request, "workgroup", workgroup) || workgroup.empty() ||
        workgroup.size() > 15 ||
        !std::all_of(workgroup.begin(), workgroup.end(), [](unsigned char c) {
          return std::isalnum(c) || c == '-' || c == '_';
        }))
      return Error("invalid workgroup");
    config.workgroup = workgroup;
    changed = true;
  } else if (action == "share_add") {
    std::string name, path;
    bool read_only = false;
    if (!GetString(request, "name", name) || !ValidShareName(name))
      return Error("invalid share name");
    if (!GetString(request, "path", path) || !InsideStorage(path))
      return Error("share path must be an existing folder under /mnt/storage");
    if (!GetBool(request, "read_only", read_only))
      return Error("read_only must be boolean");
    const std::string folded = Lower(name);
    if (std::any_of(config.shares.begin(), config.shares.end(),
                    [&](const Share &share) { return Lower(share.name) == folded; }))
      return Error("a share already uses this name");
    if (config.shares.size() >= BuiltinShares().size() + 32)
      return Error("too many custom shares");
    std::error_code error;
    const std::string resolved = fs::weakly_canonical(path, error).string();
    config.shares.push_back(
        {NewShareID(), name, resolved, false, true, read_only});
    changed = true;
  } else if (action == "share_update") {
    std::string id;
    bool enabled = false, read_only = false;
    if (!GetString(request, "id", id) || !GetBool(request, "enabled", enabled) ||
        !GetBool(request, "read_only", read_only))
      return Error("invalid share update");
    const auto found = std::find_if(config.shares.begin(), config.shares.end(),
                                    [&](const Share &share) { return share.id == id; });
    if (found == config.shares.end())
      return Error("share not found");
    found->enabled = enabled;
    found->read_only = read_only;
    changed = true;
  } else if (action == "share_delete") {
    std::string id;
    if (!GetString(request, "id", id))
      return Error("invalid share id");
    const auto found = std::find_if(config.shares.begin(), config.shares.end(),
                                    [&](const Share &share) { return share.id == id; });
    if (found == config.shares.end())
      return Error("share not found");
    if (found->builtin)
      return Error("integrated shares cannot be deleted");
    config.shares.erase(found);
    changed = true;
  } else if (action == "user_add") {
    std::string username, password;
    if (!GetString(request, "username", username) || !ValidUsername(username))
      return Error("invalid Samba username");
    if (!GetString(request, "password", password) || password.size() < 8 ||
        password.size() > 128 || !ValidCredential(password))
      return Error("password must contain 8 to 128 characters");
    if (std::find(config.users.begin(), config.users.end(), username) !=
        config.users.end())
      return Error("Samba user already exists");
    if (config.users.size() >= 32)
      return Error("too many Samba users");
    if (getpwnam(username.c_str()) != nullptr)
      return Error("a system account already uses this name");
    if (!Run({"/usr/bin/net", "-s", kAdminSmbConfig, "getlocalsid"}) ||
        !EnsureUnixUser(username) || !SetSambaPassword(username, password, true)) {
      DeleteUnixUser(username);
      return Error("could not create Samba user");
    }
    config.users.push_back(username);
    changed = true;
  } else if (action == "user_password") {
    std::string username, password;
    if (!GetString(request, "username", username) ||
        std::find(config.users.begin(), config.users.end(), username) ==
            config.users.end())
      return Error("Samba user not found");
    if (!GetString(request, "password", password) || password.size() < 8 ||
        password.size() > 128 || !ValidCredential(password))
      return Error("password must contain 8 to 128 characters");
    if (!SetSambaPassword(username, password, false))
      return Error("could not update Samba password");
  } else if (action == "user_delete") {
    std::string username;
    if (!GetString(request, "username", username))
      return Error("invalid Samba username");
    const auto found = std::find(config.users.begin(), config.users.end(), username);
    if (found == config.users.end())
      return Error("Samba user not found");
    Run({"/usr/bin/smbpasswd", "-c", kAdminSmbConfig, "-x", username});
    if (!DeleteUnixUser(username))
      return Error("could not delete Unix mapping account");
    config.users.erase(found);
    changed = true;
  } else if (action == "gateway_add") {
    Gateway gateway;
    if (!GetString(request, "name", gateway.name) ||
        !ValidGatewayName(gateway.name))
      return Error("invalid gateway name");
    if (!GetString(request, "remote", gateway.remote) ||
        !ValidRemote(gateway.remote))
      return Error("remote must use //server/share format");
    if (!GetString(request, "username", gateway.username) ||
        !ValidCredential(gateway.username))
      return Error("invalid gateway username");
    if (!GetString(request, "password", gateway.password) ||
        !ValidCredential(gateway.password))
      return Error("invalid gateway password");
    if (!GetString(request, "domain", gateway.domain) ||
        !ValidCredential(gateway.domain, true))
      return Error("invalid gateway domain");
    if (!GetBool(request, "enabled", gateway.enabled) ||
        !GetBool(request, "read_only", gateway.read_only) ||
        !GetBool(request, "virtual_media", gateway.virtual_media))
      return Error("invalid gateway options");
    if (config.gateways.size() >= 32)
      return Error("too many gateways");
    const std::string folded = Lower(gateway.name);
    if (std::any_of(config.gateways.begin(), config.gateways.end(),
                    [&](const Gateway &item) {
                      return Lower(item.name) == folded;
                    }))
      return Error("a gateway already uses this name");
    gateway.id = NewGatewayID();
    config.gateways.push_back(std::move(gateway));
    changed = true;
    gateway_changed = true;
  } else if (action == "gateway_update") {
    std::string id;
    if (!GetString(request, "id", id))
      return Error("invalid gateway id");
    const auto found = std::find_if(config.gateways.begin(), config.gateways.end(),
                                    [&](const Gateway &item) {
                                      return item.id == id;
                                    });
    if (found == config.gateways.end())
      return Error("gateway not found");
    Gateway updated = *found;
    if (!GetString(request, "name", updated.name) ||
        !ValidGatewayName(updated.name) ||
        !GetString(request, "remote", updated.remote) ||
        !ValidRemote(updated.remote) ||
        !GetString(request, "username", updated.username) ||
        !ValidCredential(updated.username) ||
        !GetString(request, "domain", updated.domain) ||
        !ValidCredential(updated.domain, true) ||
        !GetBool(request, "enabled", updated.enabled) ||
        !GetBool(request, "read_only", updated.read_only) ||
        !GetBool(request, "virtual_media", updated.virtual_media))
      return Error("invalid gateway update");
    const std::string folded = Lower(updated.name);
    if (std::any_of(config.gateways.begin(), config.gateways.end(),
                    [&](const Gateway &item) {
                      return item.id != id && Lower(item.name) == folded;
                    }))
      return Error("a gateway already uses this name");
    if (GatewayMounted(*found) && !UnmountGateway(*found))
      return Error("could not unmount the gateway before updating it");
    updated.retry_after = {};
    *found = std::move(updated);
    changed = true;
    gateway_changed = true;
  } else if (action == "gateway_password") {
    std::string id, password;
    if (!GetString(request, "id", id) ||
        !GetString(request, "password", password) ||
        !ValidCredential(password))
      return Error("invalid gateway password update");
    const auto found = std::find_if(config.gateways.begin(), config.gateways.end(),
                                    [&](const Gateway &item) {
                                      return item.id == id;
                                    });
    if (found == config.gateways.end())
      return Error("gateway not found");
    if (GatewayMounted(*found) && !UnmountGateway(*found))
      return Error("could not unmount the gateway before changing its password");
    found->password = std::move(password);
    found->retry_after = {};
    changed = true;
    gateway_changed = true;
  } else if (action == "gateway_delete") {
    std::string id;
    if (!GetString(request, "id", id))
      return Error("invalid gateway id");
    const auto found = std::find_if(config.gateways.begin(), config.gateways.end(),
                                    [&](const Gateway &item) {
                                      return item.id == id;
                                    });
    if (found == config.gateways.end())
      return Error("gateway not found");
    if (!UnmountGateway(*found))
      return Error("could not unmount the gateway before deleting it");
    unlink(CredentialPath(*found).c_str());
    std::error_code remove_error;
    fs::remove(fs::path(kGatewayRoot) / found->id, remove_error);
    config.gateways.erase(found);
    changed = true;
    gateway_changed = true;
  } else {
    return Error("unknown action");
  }

  if (changed && (!SaveGatewayCredentials(config) || !SaveConfig(config)))
    return Error("could not save Samba configuration");
  if (!Reconcile(config, gateway_changed))
    return Error("could not apply Samba configuration");
  return Success(StatusJSON(config));
}

bool WriteAll(int fd, const std::string &data) {
  std::size_t offset = 0;
  while (offset < data.size()) {
    const ssize_t count = write(fd, data.data() + offset, data.size() - offset);
    if (count < 0 && errno == EINTR)
      continue;
    if (count <= 0)
      return false;
    offset += static_cast<std::size_t>(count);
  }
  return true;
}

void ServeClient(int client, Config &config) {
  std::string input;
  char buffer[4096];
  for (;;) {
    const ssize_t count = read(client, buffer, sizeof(buffer));
    if (count < 0 && errno == EINTR)
      continue;
    if (count <= 0)
      break;
    input.append(buffer, static_cast<std::size_t>(count));
    if (input.size() > kMaxMessage) {
      WriteAll(client, Error("request is too large"));
      return;
    }
  }
  json_object *request = json_tokener_parse(input.c_str());
  if (request == nullptr || !json_object_is_type(request, json_type_object)) {
    if (request != nullptr)
      json_object_put(request);
    WriteAll(client, Error("invalid request"));
    return;
  }
  const std::string response = Handle(request, config);
  json_object_put(request);
  WriteAll(client, response);
}

int Listen() {
  unlink(kSocket);
  const int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
  if (fd < 0)
    return -1;
  sockaddr_un address{};
  address.sun_family = AF_UNIX;
  std::strncpy(address.sun_path, kSocket, sizeof(address.sun_path) - 1);
  const group *runtime_group = getgrnam(kExtensionGroup);
  if (bind(fd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) != 0 ||
      runtime_group == nullptr ||
      chown(kSocket, static_cast<uid_t>(-1), runtime_group->gr_gid) != 0 ||
      chmod(kSocket, 0660) != 0 || listen(fd, 16) != 0) {
    close(fd);
    unlink(kSocket);
    return -1;
  }
  return fd;
}

bool EnsureDirectoryMode(const char *path, mode_t mode) {
  struct stat current {};
  if (lstat(path, &current) != 0 || !S_ISDIR(current.st_mode) ||
      current.st_uid != 0 || current.st_gid != 0)
    return false;
  return (current.st_mode & 07777) == mode || chmod(path, mode) == 0;
}

std::optional<uid_t> ExtensionDataOwner() {
  struct stat current {};
  if (lstat(kExtensionData, &current) != 0 || !S_ISDIR(current.st_mode))
    return std::nullopt;
  const mode_t mode = current.st_mode & 07777;
  if (current.st_uid == 0 && current.st_gid == 0 && mode == 0755)
    return 0; // Initial directory from the runtime package.
  const passwd *owner = getpwuid(current.st_uid);
  if (!owner)
    return std::nullopt;
  const std::string_view name(owner->pw_name);
  if (name == kDedicatedUser && current.st_gid == 0 && mode == 0710)
    return current.st_uid; // Core can traverse to gateway mounts without ACLs.
  if ((name == kExtensionGroup || name == kDedicatedUser) &&
      current.st_gid == owner->pw_gid && mode == 0750)
    return current.st_uid; // Layout used by older hosts.
  return std::nullopt;
}

bool AuthorizedClient(int fd) {
  ucred peer{};
  socklen_t length = sizeof(peer);
  if (getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &peer, &length) != 0)
    return false;
  // The packaged directory remains root-owned until the host prepares the
  // frontend. In particular, a migration in progress grants no access.
  return peer.uid != 0 && ExtensionDataOwner() == peer.uid;
}

} // namespace

int main() {
  signal(SIGINT, OnSignal);
  signal(SIGTERM, OnSignal);
  signal(SIGPIPE, SIG_IGN);
  std::error_code error;
  for (const char *directory : {kData, "/data/onekvm/samba/private",
                                "/run/onekvm/samba/state",
                                "/run/onekvm/samba/cache",
                                "/run/onekvm/samba/log",
                                kCredentialRoot, kExtensionData, kGatewayRoot,
                                "/run/onekvm/samba/lock",
                                "/run/onekvm/samba/ncalrpc"})
    fs::create_directories(directory, error);
  for (const char *directory : {kData, kCredentialRoot, kExtensionData,
                                kGatewayRoot}) {
    const fs::file_status status = fs::symlink_status(directory, error);
    if (error || !fs::is_directory(status) || fs::is_symlink(status)) {
      std::cerr << "onekvm-samba-manager: unsafe data directory " << directory
                << '\n';
      return 1;
    }
  }
  if (!EnsureDirectoryMode(kData, 0700) ||
      !EnsureDirectoryMode(kCredentialRoot, 0700) ||
      !EnsureDirectoryMode("/run/onekvm/samba/state", 0755) ||
      !EnsureDirectoryMode("/run/onekvm/samba/cache", 0755) ||
      !EnsureDirectoryMode("/run/onekvm/samba/lock", 0755) ||
      !ExtensionDataOwner() ||
      !EnsureDirectoryMode(kGatewayRoot, 0755)) {
    std::cerr << "onekvm-samba-manager: secure data directories: "
              << std::strerror(errno) << '\n';
    return 1;
  }
  Config config;
  if (!LoadConfig(config)) {
    std::cerr << "onekvm-samba-manager: invalid configuration\n";
    return 1;
  }
  Reconcile(config);
  const int listener = Listen();
  if (listener < 0) {
    std::cerr << "onekvm-samba-manager: listen: " << std::strerror(errno)
              << '\n';
    return 1;
  }
  bool last_enabled = ExtensionEnabled();
  ChangeWatch changes(fs::path(kExtensionState).parent_path(), kData);
  const int mounts = open("/proc/1/mountinfo", O_RDONLY | O_CLOEXEC);
  auto recovery = std::chrono::steady_clock::now() + std::chrono::seconds(60);
  while (!stopping) {
    auto due = recovery;
    for (const auto &gateway : config.gateways) {
      if (last_enabled && gateway.enabled && gateway.retry_after != std::chrono::steady_clock::time_point{})
        due = std::min(due, gateway.retry_after);
    }
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(due - std::chrono::steady_clock::now()).count();
    pollfd descriptors[] = {{listener, POLLIN, 0}, {changes.Fd(), POLLIN, 0},
                            {mounts, POLLPRI, 0}};
    const int ready = poll(descriptors, 3, static_cast<int>(std::clamp<int64_t>(remaining, 0, 60000)));
    if (ready < 0) {
      if (errno == EINTR) continue;
      break;
    }
    if (descriptors[0].revents & POLLIN) {
      const int client = accept4(listener, nullptr, nullptr, SOCK_CLOEXEC);
      if (client >= 0) {
        if (AuthorizedClient(client))
          ServeClient(client, config);
        close(client);
      }
    }
    const int changed = changes.Drain();
    const bool expired = std::chrono::steady_clock::now() >= due;
    if (changed || expired || descriptors[2].revents & (POLLPRI | POLLERR)) {
      if (changed & (ChangeWatch::Config | ChangeWatch::Overflow)) {
        Config updated;
        // Control requests have already applied their own successful writes.
        // Do not restart smbd a second time for the resulting inotify event.
        if (LoadConfig(updated) && ConfigText(updated) != ConfigText(config)) {
          config = std::move(updated);
          Reconcile(config);
        }
      }
      const bool enabled = ExtensionEnabled();
      if (enabled != last_enabled) {
        Reconcile(config);
        last_enabled = enabled;
      }
      ReconcileGateways(config);
      changes.Arm();
      recovery = std::chrono::steady_clock::now() + std::chrono::seconds(60);
    }
  }
  if (mounts >= 0) close(mounts);
  close(listener);
  unlink(kSocket);
  Run({"/bin/systemctl", "stop", kSmbUnit});
  bool unmounted = true;
  for (Gateway &gateway : config.gateways)
    unmounted = UnmountGateway(gateway) && unmounted;
  WriteDirectoryOutput(config, false);
  return unmounted ? 0 : 1;
}
