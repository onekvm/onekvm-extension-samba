// Exercise the manager's real layout check with a synthetic stat and passwd.
#define main samba_manager_main
#include "../src/manager.cpp"
#undef main

#include <cassert>

namespace {
struct stat directory {};
std::string account_name;
passwd account {};
bool stat_ok = true;
} // namespace

extern "C" int __wrap_lstat(const char *path, struct stat *result) {
  assert(std::string_view(path) == kExtensionData);
  if (!stat_ok)
    return -1;
  *result = directory;
  return 0;
}

extern "C" passwd *__wrap_getpwuid(uid_t uid) {
  return !account_name.empty() && uid == account.pw_uid ? &account : nullptr;
}

int main() {
  constexpr uid_t dedicated_uid = 698;
  constexpr gid_t private_gid = 698;
  auto check = [](std::string name, uid_t uid, gid_t primary_group,
                  gid_t directory_group, mode_t mode,
                  std::optional<uid_t> expected) {
    account_name = std::move(name);
    account.pw_name = account_name.data();
    account.pw_uid = uid;
    account.pw_gid = primary_group;
    directory.st_uid = uid;
    directory.st_gid = directory_group;
    directory.st_mode = mode;
    assert(ExtensionDataOwner() == expected);
  };

  check(kDedicatedUser, dedicated_uid, private_gid, 0, S_IFDIR | 0710,
        dedicated_uid);
  check(kDedicatedUser, dedicated_uid, private_gid, private_gid, S_IFDIR | 0750,
        dedicated_uid);
  check(kExtensionGroup, 498, 499, 499, S_IFDIR | 0750, 498);
  check("", 0, 0, 0, S_IFDIR | 0755, 0);

  check(kExtensionGroup, 498, 499, 0, S_IFDIR | 0710, std::nullopt);
  check("other-extension", dedicated_uid, private_gid, 0, S_IFDIR | 0710,
        std::nullopt);
  check(kDedicatedUser, dedicated_uid, private_gid, private_gid, S_IFDIR | 0710,
        std::nullopt);
  check(kDedicatedUser, dedicated_uid, private_gid, 0, S_IFDIR | 0750,
        std::nullopt);
  check(kDedicatedUser, dedicated_uid, private_gid, 0, S_IFDIR | 0711,
        std::nullopt);
  check(kDedicatedUser, dedicated_uid, private_gid, 0, S_IFLNK | 0710,
        std::nullopt);
  check("", dedicated_uid, private_gid, 0, S_IFDIR | 0710, std::nullopt);
  stat_ok = false;
  check(kDedicatedUser, dedicated_uid, private_gid, 0, S_IFDIR | 0710,
        std::nullopt);
}
