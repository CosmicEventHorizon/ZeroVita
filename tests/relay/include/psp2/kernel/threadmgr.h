#pragma once
#include <chrono>
#include <cstdint>
#include <thread>
inline uint64_t sceKernelGetSystemTimeWide() {
  return std::chrono::duration_cast<std::chrono::microseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}
inline void sceKernelDelayThread(int us) {
  std::this_thread::sleep_for(std::chrono::microseconds(us));
}
