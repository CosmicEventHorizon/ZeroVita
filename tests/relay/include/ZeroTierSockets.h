#pragma once
#include <cerrno>
#include <sys/socket.h>
#include <unistd.h>
#define ZTS_MSG_DONTWAIT MSG_DONTWAIT
#define ZTS_EWOULDBLOCK EWOULDBLOCK
#define zts_errno errno
inline int zts_bsd_recv(int s, void *b, int n, int f) {
  return recv(s, b, n, f);
}
inline int zts_bsd_send(int s, const void *b, int n, int f) {
  return send(s, b, n, f | MSG_NOSIGNAL);
}
inline int zts_shutdown_wr(int s) { return shutdown(s, SHUT_WR); }
