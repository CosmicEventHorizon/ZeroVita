#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <netinet/in.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>
int test_port;
int forward_bridge(int, bool (*)());
static std::atomic<bool> running(true), release_slow(false);
static bool active() { return running.load(); }
static void require(bool ok, const char *m) {
  if (!ok) {
    fprintf(stderr, "FAIL %s\n", m);
    abort();
  }
}
static void all(int s, const char *b, size_t n) {
  while (n) {
    int r = send(s, b, n, MSG_NOSIGNAL);
    require(r > 0, "send");
    b += r;
    n -= r;
  }
}
int main() {
  int listenfd = socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  require(bind(listenfd, (sockaddr *)&a, sizeof a) == 0, "bind");
  socklen_t sz = sizeof a;
  getsockname(listenfd, (sockaddr *)&a, &sz);
  test_port = ntohs(a.sin_port);
  listen(listenfd, 4);
  std::vector<std::thread> handlers;
  std::thread server([&] {
    for (int i = 0; i < 4; ++i) {
      int c = accept(listenfd, nullptr, nullptr);
      require(c >= 0, "accept");
      handlers.emplace_back([c] {
        char buf[4096];
        int first = 1;
        for (;;) {
          int n = recv(c, buf, sizeof buf, 0);
          if (n <= 0)
            break;
          if (first && buf[0] == 's')
            while (!release_slow.load())
              std::this_thread::sleep_for(std::chrono::milliseconds(1));
          first = 0;
          all(c, buf, n);
        }
        shutdown(c, SHUT_WR);
        close(c);
      });
    }
  });
  std::vector<std::thread> clients;
  std::atomic<int> complete(0);
  for (int k = 0; k < 4; ++k)
    clients.emplace_back([&, k] {
      int pair[2];
      require(socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0, "pair");
      std::thread relay([&] {
        forward_bridge(pair[1], active);
        close(pair[1]);
      });
      std::vector<char> expected(131072), received;
      for (size_t i = 0; i < expected.size(); ++i)
        expected[i] = char((i * 17 + k * 41) % 251);
      expected[0] = k == 0 ? 's' : 'f';
      all(pair[0], expected.data(), expected.size());
      shutdown(pair[0], SHUT_WR);
      char buf[4096];
      for (;;) {
        int n = recv(pair[0], buf, sizeof buf, 0);
        if (n <= 0)
          break;
        received.insert(received.end(), buf, buf + n);
      }
      require(received == expected, "independent concurrent byte streams");
      close(pair[0]);
      relay.join();
      complete.fetch_add(1);
    });
  auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(8);
  while (complete.load() < 3 && std::chrono::steady_clock::now() < deadline)
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  require(complete.load() == 3,
          "three clients complete while slow command is held");
  release_slow = true;
  for (auto &t : clients)
    t.join();
  server.join();
  for (auto &t : handlers)
    t.join();
  int idle[2];
  require(socketpair(AF_UNIX, SOCK_STREAM, 0, idle) == 0, "idle pair");
  std::thread idle_backend([&] {
    int c = accept(listenfd, nullptr, nullptr);
    require(c >= 0, "idle accept");
    char byte;
    require(recv(c, &byte, 1, 0) == 0, "idle backend released");
    close(c);
  });
  std::thread idle_relay([&] {
    forward_bridge(idle[1], active);
    close(idle[1]);
  });
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  auto stopped = std::chrono::steady_clock::now();
  running = false;
  idle_relay.join();
  idle_backend.join();
  require(std::chrono::steady_clock::now() - stopped < std::chrono::seconds(1),
          "idle relay stops promptly");
  close(idle[0]);
  close(listenfd);
  puts("PASS: four simultaneous 128 KiB streams match; three finish while one "
       "backend is stalled; idle relay cancels promptly");
}
