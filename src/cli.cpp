#include <json-c/json.h>

#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <cerrno>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <iostream>
#include <iterator>
#include <string>

namespace {

constexpr const char *kSocket = "/run/onekvm/samba/control.sock";
constexpr std::size_t kMaxMessage = 1U << 20;

int Fail(const std::string &message) {
  std::cerr << "onekvm-extension-samba: " << message << '\n';
  return 1;
}

bool WriteAll(int fd, const std::string &data) {
  std::size_t offset = 0;
  while (offset < data.size()) {
    const ssize_t written = write(fd, data.data() + offset, data.size() - offset);
    if (written < 0 && errno == EINTR)
      continue;
    if (written <= 0)
      return false;
    offset += static_cast<std::size_t>(written);
  }
  return true;
}

} // namespace

int main(int argc, char **argv) {
  if (argc < 2)
    return Fail("missing command");

  std::string input{std::istreambuf_iterator<char>(std::cin), {}};
  if (input.size() > kMaxMessage)
    return Fail("request is too large");
  const auto first = std::find_if_not(input.begin(), input.end(), [](unsigned char c) {
    return std::isspace(c) != 0;
  });
  const auto last = std::find_if_not(input.rbegin(), input.rend(), [](unsigned char c) {
    return std::isspace(c) != 0;
  }).base();
  if (first == input.end() || std::string(first, last) == "null")
    input = "{}";

  json_tokener *tokener = json_tokener_new_ex(32);
  json_object *request = json_tokener_parse_ex(
      tokener, input.data(), static_cast<int>(input.size()));
  const bool valid = json_tokener_get_error(tokener) == json_tokener_success &&
                     request != nullptr &&
                     json_object_is_type(request, json_type_object);
  json_tokener_free(tokener);
  if (!valid) {
    if (request != nullptr)
      json_object_put(request);
    return Fail("invalid JSON request");
  }
  json_object_object_add(request, "action", json_object_new_string(argv[1]));
  const std::string encoded =
      json_object_to_json_string_ext(request, JSON_C_TO_STRING_PLAIN);
  json_object_put(request);

  const int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
  if (fd < 0)
    return Fail(std::string("socket: ") + std::strerror(errno));
  sockaddr_un address{};
  address.sun_family = AF_UNIX;
  std::strncpy(address.sun_path, kSocket, sizeof(address.sun_path) - 1);
  if (connect(fd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) != 0) {
    const std::string error = std::strerror(errno);
    close(fd);
    return Fail("Samba manager is unavailable: " + error);
  }
  if (!WriteAll(fd, encoded) || shutdown(fd, SHUT_WR) != 0) {
    close(fd);
    return Fail("send request failed");
  }

  std::string response;
  char buffer[4096];
  for (;;) {
    const ssize_t count = read(fd, buffer, sizeof(buffer));
    if (count < 0 && errno == EINTR)
      continue;
    if (count < 0) {
      close(fd);
      return Fail(std::string("read response: ") + std::strerror(errno));
    }
    if (count == 0)
      break;
    response.append(buffer, static_cast<std::size_t>(count));
    if (response.size() > kMaxMessage) {
      close(fd);
      return Fail("response is too large");
    }
  }
  close(fd);
  if (response.empty())
    return Fail("empty response");

  json_object *decoded = json_tokener_parse(response.c_str());
  if (decoded == nullptr)
    return Fail("invalid response");
  json_object *error = nullptr;
  if (json_object_object_get_ex(decoded, "error", &error) &&
      json_object_is_type(error, json_type_string)) {
    const std::string message = json_object_get_string(error);
    json_object_put(decoded);
    return Fail(message);
  }
  json_object_put(decoded);
  std::cout << response << '\n';
  return 0;
}
