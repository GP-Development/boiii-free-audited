#pragma once

#include <std_include.hpp>

// The LAN check for the whole process. The demonware component replaces the
// Winsock functions the engine imports, which other DLLs in the game never
// notice. This one changes the functions inside Windows' own DLLs, so that a
// mod's DLL, a driver or Windows itself can't open a connection to the internet
// from the game either
namespace network_guard {
// While one of these exists, this thread may send to 255.255.255.255. Only
// lan_socket::send_broadcast needs that, to find games on the local network
class broadcast_scope {
public:
  broadcast_scope();
  ~broadcast_scope();
  broadcast_scope(const broadcast_scope &) = delete;
  broadcast_scope &operator=(const broadcast_scope &) = delete;
};

// Names Windows answers without asking a DNS server. Joining by IP and finding
// our own LAN address need them
bool is_local_name(const char *name);

// Logs the name and sets the "host not found" error
void refuse_lookup(const std::string &name);

// Anything but ASCII becomes a question mark, so a wide name can't turn into
// one of the local names on the way
std::string narrow(const wchar_t *name);
} // namespace network_guard
