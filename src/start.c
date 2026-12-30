#include "state.h"
#include "host.h"
#include <psp2/io/fcntl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <taihen.h>

static int read_host(HostStatus *host) {
    int fd = sceIoOpen(ZV_HOST_STATUS, SCE_O_RDONLY, 0);
    if (fd < 0) return 0;
    int length = sceIoRead(fd, host, sizeof *host);
    sceIoClose(fd);
    uint64_t now = sceKernelGetSystemTimeWide();
    return length == sizeof *host && host->magic == ZV_HOST_MAGIC &&
        host->version == ZV_HOST_VERSION && host->updated <= now &&
        now - host->updated < UINT64_C(7000000);
}

int start_background(uint64_t network) {
    int rc = 0;
    if (path_exists(STOP_PATH)) rc = sceIoRemove(STOP_PATH);
    HostStatus host = {0};
    if (rc >= 0 && !read_host(&host)) {
        rc = taiLoadStartKernelModule(ZV_HOST_PATH, 4, ZV_HOST_ARGUMENT, 0);
        if (rc >= 0) {
            int ready = 0;
            for (int i = 0; i < 40; ++i) {
                if (read_host(&host) && host.phase == HOST_RUNNING && path_exists(ZV_SHELL_READY)) { ready = 1; break; }
                sceKernelDelayThread(100000);
            }
            if (!ready) rc = -1;
        }
    }
    if (rc >= 0 && read_host(&host) && host.phase == HOST_ERROR) rc = host.error < 0 ? host.error : -1;
    if (rc >= 0) rc = write_file(ZV_HOST_START, "", 0);
    if (rc < 0) {
        Status status = {.network = network, .updated = sceKernelGetSystemTimeWide(),
                         .phase = FAILED, .error = rc};
        write_file(STATUS_PATH, &status, sizeof status);
    }
    return rc;
}
