cmake_minimum_required(VERSION 3.16)
project(ZeroVita LANGUAGES C CXX)

include("${VITASDK}/share/vita.cmake")
set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(zerovita src/launcher.c src/start.c src/state.c)
target_link_libraries(zerovita PRIVATE taihen_stub SceLibKernel_stub
    SceProcessmgr_stub SceIofilemgr_stub SceAppMgr_stub
    SceCtrl_stub SceDisplay_stub SceGxm_stub_weak)
set(VITA_MAKE_FSELF_FLAGS "-a 0x2f00000000000001 -m 0x2000 -at 0x0")
vita_create_self(eboot.bin zerovita UNSAFE)

add_executable(zerovita-service src/service.cpp src/relay.cpp src/state.c)
target_link_options(zerovita-service PRIVATE "-Wl,--wrap=_vita_net_init")
target_include_directories(zerovita-service PRIVATE "${ZT_SOURCE}/include"
    "${ZT_SOURCE}/ext/ZeroTierOne/include")
target_compile_options(zerovita-service PRIVATE -Os -fno-tree-vectorize)
target_link_libraries(zerovita-service PRIVATE "${ZT_LIBRARY}"
    SceNet_stub SceSysmodule_stub SceIofilemgr_stub SceLibKernel_stub pthread)
set(VITA_MAKE_FSELF_FLAGS "-a 0x2f00000000000001 -m 0x4000 -at 0x03")
vita_create_self(eboot2.bin zerovita-service UNSAFE)

# Small runtime loader and SceShell supervisor. The network stack remains in
# the AppMgr-managed background service.
add_executable(zerovita-host src/host.c)
target_compile_options(zerovita-host PRIVATE -Os -Wall -Wextra)
target_link_options(zerovita-host PRIVATE -nostdlib)
target_link_libraries(zerovita-host PRIVATE SceModulemgrForDriver_stub
    SceModulemgrForKernel_stub SceSysrootForDriver_stub SceThreadmgrForDriver_stub
    SceIofilemgrForDriver_stub SceSysclibForDriver_stub gcc)
set(VITA_MAKE_FSELF_FLAGS "")
set(VITA_ELF_CREATE_FLAGS "")
vita_create_self(host.skprx zerovita-host CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/src/host.yml" UNSAFE)
add_executable(zerovita-shell src/shell.c src/state.c)
target_compile_options(zerovita-shell PRIVATE -Os -Wall -Wextra)
target_link_options(zerovita-shell PRIVATE -nostdlib)
target_link_libraries(zerovita-shell PRIVATE taihen_stub SceAppMgr_stub
    SceLibKernel_stub SceKernelThreadMgr_stub SceIofilemgr_stub SceKernelModulemgr_stub gcc)
vita_create_self(shell.suprx zerovita-shell CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/src/shell.yml" UNSAFE)
