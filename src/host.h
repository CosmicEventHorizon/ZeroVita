#ifndef ZEROVITA_HOST_H
#define ZEROVITA_HOST_H
#include <stdint.h>
#define ZV_HOST_MAGIC UINT32_C(0x5a564854)
#define ZV_HOST_VERSION 2
#define ZV_HOST_PATH "ux0:app/DSDSZT003/host.skprx"
#define ZV_SHELL_PATH "ux0:app/DSDSZT003/shell.suprx"
#define ZV_HOST_STATUS "ux0:data/zerovita/host.bin"
#define ZV_HOST_START "ux0:data/zerovita/host-start"
#define ZV_HOST_STOP "ux0:data/zerovita/stop"
#define ZV_HOST_ARGUMENT "ZVHT"
#define ZV_SHELL_READY "ux0:data/zerovita/shell-ready"
#define ZV_SERVICE_ID "DSDSZT004"
enum { HOST_IDLE, HOST_RUNNING, HOST_STOPPING, HOST_ERROR };
typedef struct HostStatus {
    uint32_t magic, version;
    uint64_t updated;
    int32_t pid, module, error, phase;
} HostStatus;
#endif
