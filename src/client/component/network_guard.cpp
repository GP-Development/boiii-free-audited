#include <std_include.hpp>

#include "network_guard.hpp"

#include <loader/component_loader.hpp>

#include <utils/concurrency.hpp>
#include <utils/hook.hpp>
#include <utils/host_name.hpp>
#include <utils/lan_address.hpp>
#include <utils/nt.hpp>
#include <utils/printable.hpp>
#include <utils/string.hpp>

#include <mswsock.h>

namespace network_guard {
namespace {
thread_local uint32_t broadcasts_allowed = 0;
// Windows' lookup functions call each other, so only the first is checked
thread_local uint32_t lookup_depth = 0;

class lookup_scope {
public:
  lookup_scope() { ++lookup_depth; }
  ~lookup_scope() { --lookup_depth; }
  lookup_scope(const lookup_scope &) = delete;
  lookup_scope &operator=(const lookup_scope &) = delete;
};

// Never removed: the check has to last as long as the process does
utils::hook::detour &permanent_hook() { return *new utils::hook::detour(); }

utils::hook::detour &connect_hook = permanent_hook();
utils::hook::detour &sendto_hook = permanent_hook();
utils::hook::detour &wsa_connect_hook = permanent_hook();
utils::hook::detour &wsa_send_to_hook = permanent_hook();
utils::hook::detour &wsa_send_msg_hook = permanent_hook();
utils::hook::detour &wsa_recv_from_hook = permanent_hook();
utils::hook::detour &wsa_ioctl_hook = permanent_hook();
utils::hook::detour &getaddrinfo_hook = permanent_hook();
utils::hook::detour &get_addr_info_w_hook = permanent_hook();
utils::hook::detour &get_addr_info_ex_w_hook = permanent_hook();
utils::hook::detour &gethostbyname_hook = permanent_hook();

bool is_allowed_ipv4(const uint32_t network_order) {
  return utils::lan_address::is_lan(ntohl(network_order)) ||
         (broadcasts_allowed && network_order == INADDR_BROADCAST);
}

// Whether a socket may send to or connect to this address. Something too short
// or missing is left to Windows, which refuses it with the right error
bool is_allowed(const sockaddr *address, const int length) {
  if (!address || length < static_cast<int>(sizeof(address->sa_family))) {
    return true;
  }
  switch (address->sa_family) {
  case AF_UNSPEC: // Undoes a connect
  case AF_UNIX:   // Never leaves this PC
    return true;
  case AF_INET: {
    if (std::cmp_less(length, sizeof(sockaddr_in))) {
      return true;
    }
    sockaddr_in ipv4{};
    std::memcpy(&ipv4, address, sizeof(ipv4));
    return is_allowed_ipv4(ipv4.sin_addr.s_addr);
  }
  case AF_INET6: {
    // The game only plays over IPv4. Other DLLs may talk to this PC itself
    if (std::cmp_less(length, sizeof(sockaddr_in6))) {
      return true;
    }
    sockaddr_in6 ipv6{};
    std::memcpy(&ipv6, address, sizeof(ipv6));
    if (IN6_IS_ADDR_V4MAPPED(&ipv6.sin6_addr)) {
      uint32_t ipv4 = 0;
      std::memcpy(&ipv4, &ipv6.sin6_addr.s6_addr[12], sizeof(ipv4));
      return is_allowed_ipv4(ipv4);
    }
    return IN6_IS_ADDR_LOOPBACK(&ipv6.sin6_addr);
  }
  default:
    return false;
  }
}

void report(const char *function, const sockaddr *address) {
  static std::atomic_uint32_t reports = 0;
  if (reports.fetch_add(1) >= 50) {
    return;
  }
  if (address && address->sa_family == AF_INET) {
    const in_addr &ip =
        reinterpret_cast<const sockaddr_in *>(address)->sin_addr;
    const uint32_t host_order = ntohl(ip.s_addr);
    printf("[ network ]: Blocked %s to %u.%u.%u.%u, which is not on the local "
           "network\n",
           function, host_order >> 24, host_order >> 16 & 0xFF,
           host_order >> 8 & 0xFF, host_order & 0xFF);
  } else {
    printf("[ network ]: Blocked %s\n", function);
  }
}

int refuse(const char *function, const sockaddr *address = nullptr) {
  report(function, address);
  WSASetLastError(WSAENETUNREACH);
  return SOCKET_ERROR;
}

int WSAAPI connect_guard(const SOCKET s, const sockaddr *name,
                         const int length) {
  return is_allowed(name, length) ? connect_hook.invoke<int>(s, name, length)
                                  : refuse("connect", name);
}

int WSAAPI wsa_connect_guard(const SOCKET s, const sockaddr *name,
                             const int length, WSABUF *caller, WSABUF *callee,
                             QOS *sqos, QOS *gqos) {
  return is_allowed(name, length)
             ? wsa_connect_hook.invoke<int>(s, name, length, caller, callee,
                                            sqos, gqos)
             : refuse("WSAConnect", name);
}

int WSAAPI sendto_guard(const SOCKET s, const char *data, const int length,
                        const int flags, const sockaddr *to,
                        const int to_length) {
  return is_allowed(to, to_length)
             ? sendto_hook.invoke<int>(s, data, length, flags, to, to_length)
             : refuse("sendto", to);
}

int WSAAPI wsa_send_to_guard(const SOCKET s, WSABUF *buffers, const DWORD count,
                             DWORD *sent, const DWORD flags, const sockaddr *to,
                             const int to_length, WSAOVERLAPPED *overlapped,
                             LPWSAOVERLAPPED_COMPLETION_ROUTINE done) {
  return is_allowed(to, to_length)
             ? wsa_send_to_hook.invoke<int>(s, buffers, count, sent, flags, to,
                                            to_length, overlapped, done)
             : refuse("WSASendTo", to);
}

int WSAAPI wsa_send_msg_guard(const SOCKET s, WSAMSG *message,
                              const DWORD flags, DWORD *sent,
                              WSAOVERLAPPED *overlapped,
                              LPWSAOVERLAPPED_COMPLETION_ROUTINE done) {
  if (message && !is_allowed(message->name, message->namelen)) {
    return refuse("WSASendMsg", message->name);
  }
  return wsa_send_msg_hook.invoke<int>(s, message, flags, sent, overlapped,
                                       done);
}

// The engine receives through lan_socket, which drops what comes from elsewhere
int WSAAPI wsa_recv_from_guard(const SOCKET s, WSABUF *buffers,
                               const DWORD count, DWORD *received, DWORD *flags,
                               sockaddr *from, int *from_length,
                               WSAOVERLAPPED *overlapped,
                               LPWSAOVERLAPPED_COMPLETION_ROUTINE done) {
  const int result = wsa_recv_from_hook.invoke<int>(
      s, buffers, count, received, flags, from, from_length, overlapped, done);
  if (result == 0 && !overlapped && from && from_length &&
      !is_allowed(from, *from_length)) {
    WSASetLastError(WSAEWOULDBLOCK);
    return SOCKET_ERROR;
  }
  return result;
}

// These take a list of addresses, or look one up themselves. Nothing here needs
// them
template <typename Result, Result Failure> Result WSAAPI refuse_call() {
  refuse("a connection by name or list");
  return Failure;
}

// Windows hands these two out through WSAIoctl instead of exporting them
std::atomic<LPFN_CONNECTEX> original_connect_ex = nullptr;
BOOL PASCAL connect_ex_guard(const SOCKET s, const sockaddr *name,
                             const int length, void *data, const DWORD size,
                             DWORD *sent, OVERLAPPED *overlapped) {
  const LPFN_CONNECTEX original = original_connect_ex;
  if (!original || !is_allowed(name, length)) {
    refuse("ConnectEx", name);
    return FALSE;
  }
  return original(s, name, length, data, size, sent, overlapped);
}

int WSAAPI wsa_ioctl_guard(const SOCKET s, const DWORD code, void *in,
                           const DWORD in_size, void *out, const DWORD out_size,
                           DWORD *returned, WSAOVERLAPPED *overlapped,
                           LPWSAOVERLAPPED_COMPLETION_ROUTINE done) {
  // Leads to functions that send without passing any of the checks above
  if (code == SIO_GET_MULTIPLE_EXTENSION_FUNCTION_POINTER) {
    refuse("Registered I/O");
    WSASetLastError(WSAEOPNOTSUPP);
    return SOCKET_ERROR;
  }

  const int result = wsa_ioctl_hook.invoke<int>(
      s, code, in, in_size, out, out_size, returned, overlapped, done);
  if (result != 0 || code != SIO_GET_EXTENSION_FUNCTION_POINTER ||
      in_size < sizeof(GUID) || out_size < sizeof(void *)) {
    return result;
  }

  constexpr GUID connect_ex = WSAID_CONNECTEX;
  constexpr GUID send_msg = WSAID_WSASENDMSG;
  void *replacement = nullptr;
  if (std::memcmp(in, &connect_ex, sizeof(GUID)) == 0) {
    LPFN_CONNECTEX original = nullptr;
    std::memcpy(&original, out, sizeof(original));
    if (original != connect_ex_guard) {
      original_connect_ex = original;
    }
    replacement = reinterpret_cast<void *>(connect_ex_guard);
  } else if (std::memcmp(in, &send_msg, sizeof(GUID)) == 0) {
    replacement = reinterpret_cast<void *>(wsa_send_msg_guard);
  }
  if (replacement) {
    std::memcpy(out, &replacement, sizeof(replacement));
  }
  return result;
}

int WSAAPI getaddrinfo_guard(const char *name, const char *service,
                             const addrinfo *hints, addrinfo **result) {
  if (!lookup_depth && !is_local_name(name)) {
    refuse_lookup(name);
    if (result) {
      *result = nullptr;
    }
    return EAI_NONAME;
  }
  const lookup_scope _;
  return getaddrinfo_hook.invoke<int>(name, service, hints, result);
}

int WSAAPI get_addr_info_w_guard(const wchar_t *name, const wchar_t *service,
                                 const ADDRINFOW *hints, ADDRINFOW **result) {
  if (!lookup_depth && name && !is_local_name(narrow(name).c_str())) {
    refuse_lookup(narrow(name));
    if (result) {
      *result = nullptr;
    }
    return EAI_NONAME;
  }
  const lookup_scope _;
  return get_addr_info_w_hook.invoke<int>(name, service, hints, result);
}

int WSAAPI get_addr_info_ex_w_guard(const wchar_t *name, const wchar_t *service,
                                    const DWORD name_space, GUID *provider,
                                    const ADDRINFOEXW *hints,
                                    ADDRINFOEXW **result, timeval *timeout,
                                    OVERLAPPED *overlapped,
                                    LPLOOKUPSERVICE_COMPLETION_ROUTINE done,
                                    HANDLE *handle) {
  if (!lookup_depth && name && !is_local_name(narrow(name).c_str())) {
    refuse_lookup(narrow(name));
    if (result) {
      *result = nullptr;
    }
    return EAI_NONAME;
  }
  const lookup_scope _;
  return get_addr_info_ex_w_hook.invoke<int>(name, service, name_space,
                                             provider, hints, result, timeout,
                                             overlapped, done, handle);
}

#pragma warning(push)
#pragma warning(disable : 4996)
hostent *WSAAPI gethostbyname_guard(const char *name) {
  if (!lookup_depth && !is_local_name(name)) {
    refuse_lookup(name);
    return nullptr;
  }
  const lookup_scope _;
  return gethostbyname_hook.invoke<hostent *>(name);
}
#pragma warning(pop)

// Windows' own web clients. A socket they open is refused above as well, but
// they can also hand the work to another process
void *WINAPI refuse_web_session() {
  report("a web request", nullptr);
  SetLastError(ERROR_ACCESS_DENIED);
  return nullptr;
}

HRESULT WINAPI refuse_web_download() {
  report("a web download", nullptr);
  return E_ACCESSDENIED;
}

void guard(const HMODULE module, const char *function, void *stub,
           utils::hook::detour &hook = permanent_hook()) {
  void *const target =
      reinterpret_cast<void *>(GetProcAddress(module, function));
  if (!target) {
    throw std::runtime_error(std::string("Windows has no function named ") +
                             function);
  }
  hook.create(target, stub);
}

// Playing doesn't depend on these, so a Windows version without one is fine
void guard_web_client(const wchar_t *library,
                      const std::initializer_list<const char *> &functions,
                      void *stub) {
  const HMODULE module =
      LoadLibraryExW(library, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
  for (const char *function : functions) {
    try {
      if (module) {
        guard(module, function, stub);
      }
    } catch (const std::exception &e) {
      printf("[ network ]: %s is not blocked: %s\n", function, e.what());
    }
  }
}

// Winsock functions that were looked at: they can't reach a new address, or a
// check covers them
constexpr const char *KNOWN_IMPORTS[] = {
    "WSAAsyncSelect",
    "WSACleanup",
    "WSACloseEvent",
    "WSAConnect",
    "WSACreateEvent",
    "WSAEnumNetworkEvents",
    "WSAEventSelect",
    "WSAGetLastError",
    "WSAGetOverlappedResult",
    "WSAIoctl",
    "WSARecv",
    "WSARecvFrom",
    "WSAResetEvent",
    "WSASend",
    "WSASendTo",
    "WSASetEvent",
    "WSASetLastError",
    "WSASocketA",
    "WSASocketW",
    "WSAStartup",
    "WSAWaitForMultipleEvents",
    "__WSAFDIsSet",
    "accept",
    "bind",
    "closesocket",
    "connect",
    "freeaddrinfo",
    "getaddrinfo",
    "gethostbyname",
    "gethostname",
    "getnameinfo",
    "getpeername",
    "getprotobyname",
    "getservbyname",
    "getsockname",
    "getsockopt",
    "htonl",
    "htons",
    "inet_addr",
    "inet_ntoa",
    "inet_ntop",
    "inet_pton",
    "ioctlsocket",
    "listen",
    "ntohl",
    "ntohs",
    "recv",
    "recvfrom",
    "select",
    "send",
    "sendto",
    "setsockopt",
    "shutdown",
    "socket",
};

// The engine is closed source, so say so if it can use the network in a way
// nobody has looked at yet
void report_unknown_imports() {
  constexpr const char *network_libraries[] = {
      "ws2_32.dll",   "wsock32.dll",  "mswsock.dll", "winhttp.dll",
      "wininet.dll",  "urlmon.dll",   "dnsapi.dll",  "httpapi.dll",
      "rasapi32.dll", "websocket.dll"};

  const utils::nt::library game{};
  const IMAGE_DATA_DIRECTORY &directory =
      game.get_optional_header()->DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
  if (!directory.VirtualAddress || !directory.Size) {
    return;
  }

  for (auto *descriptor = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR *>(
           game.get_ptr() + directory.VirtualAddress);
       descriptor->Name; ++descriptor) {
    const char *library =
        reinterpret_cast<const char *>(game.get_ptr() + descriptor->Name);
    if (std::ranges::none_of(network_libraries, [library](const char *name) {
          return _stricmp(name, library) == 0;
        })) {
      continue;
    }

    const HMODULE module = GetModuleHandleA(library);
    const DWORD thunks = descriptor->OriginalFirstThunk
                             ? descriptor->OriginalFirstThunk
                             : descriptor->FirstThunk;
    for (auto *thunk = reinterpret_cast<const IMAGE_THUNK_DATA64 *>(
             game.get_ptr() + thunks);
         module && descriptor->OriginalFirstThunk && thunk->u1.AddressOfData;
         ++thunk) {
      std::string name;
      const char *lookup = nullptr;
      if (IMAGE_SNAP_BY_ORDINAL64(thunk->u1.Ordinal)) {
        const WORD ordinal = IMAGE_ORDINAL64(thunk->u1.Ordinal);
        name = std::format("#{}", ordinal);
        lookup = MAKEINTRESOURCEA(ordinal);
      } else {
        lookup = reinterpret_cast<const IMAGE_IMPORT_BY_NAME *>(
                     game.get_ptr() + thunk->u1.AddressOfData)
                     ->Name;
        name = lookup;
      }

      const FARPROC target = GetProcAddress(module, lookup);
      if (std::ranges::none_of(KNOWN_IMPORTS,
                               [module, target](const char *known) {
                                 return GetProcAddress(module, known) == target;
                               })) {
        printf("[ network ]: The game can use %s from %s, which has no check "
               "of its own\n",
               name.c_str(), library);
      }
    }
  }
}
} // namespace

broadcast_scope::broadcast_scope() { ++broadcasts_allowed; }
broadcast_scope::~broadcast_scope() { --broadcasts_allowed; }

bool is_local_name(const char *name) {
  if (!name || utils::host_name::is_ipv4(name)) {
    return true;
  }

  char own_name[256]{};
  if (gethostname(own_name, sizeof(own_name) - 1) != 0) {
    own_name[0] = '\0';
  }
  return utils::host_name::is_this_pc(name, own_name);
}

void refuse_lookup(const std::string &name) {
  static utils::concurrency::container<utils::host_name::refused_names> logged;

  const std::string printable = utils::printable::text(name, 128);
  using report = utils::host_name::refused_names::report;
  switch (logged.access<report>([&](utils::host_name::refused_names &names) {
    return names.add(printable);
  })) {
  case report::NAME:
    printf("[ network ]: Refused to look up \"%s\"\n", printable.c_str());
    break;
  case report::LIMIT_REACHED:
    printf("[ network ]: Further refused names are not logged\n");
    break;
  case report::NOTHING:
    break;
  }
  WSASetLastError(WSAHOST_NOT_FOUND);
}

std::string narrow(const wchar_t *name) {
  std::string result;
  for (; name && *name; ++name) {
    result += *name < 0x80 ? static_cast<char>(*name) : '?';
  }
  return result;
}

struct component final : generic_component {
  DEFINE_COMPONENT_NAME("network_guard");

  // Runs before any of the engine's code. An exception stops the game from
  // starting, which is better than starting it without the check
  void post_load() override {
    const HMODULE winsock =
        LoadLibraryExW(L"ws2_32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!winsock) {
      throw std::runtime_error("Windows' ws2_32.dll could not be loaded");
    }

    const auto guard_winsock = [winsock](const char *function, auto *stub,
                                         auto &...hook) {
      guard(winsock, function, reinterpret_cast<void *>(stub), hook...);
    };
    guard_winsock("connect", connect_guard, connect_hook);
    guard_winsock("sendto", sendto_guard, sendto_hook);
    guard_winsock("WSAConnect", wsa_connect_guard, wsa_connect_hook);
    guard_winsock("WSASendTo", wsa_send_to_guard, wsa_send_to_hook);
    guard_winsock("WSASendMsg", wsa_send_msg_guard, wsa_send_msg_hook);
    guard_winsock("WSARecvFrom", wsa_recv_from_guard, wsa_recv_from_hook);
    guard_winsock("WSAIoctl", wsa_ioctl_guard, wsa_ioctl_hook);
    guard_winsock("WSAConnectByNameA", refuse_call<BOOL, FALSE>);
    guard_winsock("WSAConnectByNameW", refuse_call<BOOL, FALSE>);
    guard_winsock("WSAConnectByList", refuse_call<BOOL, FALSE>);
    guard_winsock("WSAJoinLeaf", refuse_call<SOCKET, INVALID_SOCKET>);
    guard_winsock("getaddrinfo", getaddrinfo_guard, getaddrinfo_hook);
    guard_winsock("GetAddrInfoW", get_addr_info_w_guard, get_addr_info_w_hook);
    guard_winsock("GetAddrInfoExW", get_addr_info_ex_w_guard,
                  get_addr_info_ex_w_hook);
    guard_winsock("gethostbyname", gethostbyname_guard, gethostbyname_hook);

    guard_web_client(L"winhttp.dll", {"WinHttpOpen"},
                     reinterpret_cast<void *>(refuse_web_session));
    guard_web_client(L"wininet.dll", {"InternetOpenA", "InternetOpenW"},
                     reinterpret_cast<void *>(refuse_web_session));
    guard_web_client(L"urlmon.dll",
                     {"URLDownloadToFileA", "URLDownloadToFileW",
                      "URLDownloadToCacheFileA", "URLDownloadToCacheFileW",
                      "URLOpenBlockingStreamA", "URLOpenBlockingStreamW",
                      "URLOpenStreamA", "URLOpenStreamW"},
                     reinterpret_cast<void *>(refuse_web_download));

    report_unknown_imports();
  }
};
} // namespace network_guard

REGISTER_COMPONENT(network_guard::component)
