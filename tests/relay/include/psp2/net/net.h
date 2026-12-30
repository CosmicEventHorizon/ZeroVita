#pragma once
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#define SCE_NET_AF_INET AF_INET
#define SCE_NET_SOCK_STREAM SOCK_STREAM
#define SCE_NET_INADDR_LOOPBACK INADDR_LOOPBACK
#define SCE_NET_MSG_DONTWAIT MSG_DONTWAIT
#define SCE_NET_ERROR_EWOULDBLOCK (-EWOULDBLOCK)
#define SCE_NET_SHUT_WR SHUT_WR
#define SCE_NET_SOL_SOCKET SOL_SOCKET
#define SCE_NET_SO_NBIO 0x1100
#define SCE_NET_ERROR_EISCONN (-EISCONN)
#define SCE_NET_ERROR_EINPROGRESS (-EINPROGRESS)
#define SCE_NET_ERROR_EALREADY (-EALREADY)
inline int sceNetSetsockopt(int s, int, int, const void *, int) {
  return fcntl(s, F_SETFL, O_NONBLOCK);
}
using SceNetSockaddr = sockaddr;
struct SceNetSockaddrIn {
  unsigned char sin_len, sin_family;
  uint16_t sin_port;
  in_addr sin_addr;
  char pad[8];
};
extern int test_port;
inline int sceNetSocket(const char *, int a, int b, int c) {
  return socket(a, b, c);
}
inline int sceNetSocketClose(int s) { return close(s); }
inline uint16_t sceNetHtons(int n) { return htons(n); }
inline uint32_t sceNetHtonl(int n) { return htonl(n); }
inline int sceNetConnect(int s, SceNetSockaddr *, int) {
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  a.sin_port = htons(test_port);
  int r = connect(s, (sockaddr *)&a, sizeof a);
  return r < 0 ? -errno : r;
}
inline int sceNetSend(int s, const void *b, int n, int f) {
  int r = send(s, b, n, f | MSG_NOSIGNAL);
  return r < 0 ? -errno : r;
}
inline int sceNetRecv(int s, void *b, int n, int f) {
  int r = recv(s, b, n, f);
  return r < 0 ? -errno : r;
}
inline int sceNetShutdown(int s, int h) { return shutdown(s, h); }
