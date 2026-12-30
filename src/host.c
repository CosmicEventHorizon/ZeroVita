/* Runtime loader: inject only the small launch/watchdog module into SceShell.
 * No process budgets, application execution, or boot configuration changes. */
#include "host.h"
#include <string.h>
#include <psp2kern/kernel/modulemgr.h>
#include <psp2kern/kernel/sysroot.h>
#include <psp2kern/kernel/threadmgr.h>
#include <psp2kern/io/fcntl.h>
static volatile int running;
static SceUID worker = -1;
static HostStatus host = {ZV_HOST_MAGIC, ZV_HOST_VERSION, 0, -1, -1, 0, HOST_IDLE};
static void report(void) {
    host.updated = ksceKernelGetSystemTimeWide();
    int f = ksceIoOpen(ZV_HOST_STATUS, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666);
    if (f >= 0) { ksceIoWrite(f, &host, sizeof host); ksceIoClose(f); }
}
static int host_main(SceSize a, void *b) {
    (void)a; (void)b;
    uint64_t retry_after = 0;
    while (running) {
        uint64_t now = ksceKernelGetSystemTimeWide();
        int pid = ksceKernelSysrootGetShellPid();
        if (pid > 0 && (pid != host.pid || (host.module < 0 && now >= retry_after))) {
            host.pid = pid;
            int status = -1;
            host.module = ksceKernelLoadStartModuleForPid(pid, ZV_SHELL_PATH, 0, 0, 0, 0, &status);
            host.error = host.module < 0 ? host.module : status;
            host.phase = host.error < 0 ? HOST_ERROR : HOST_RUNNING;
            retry_after = now + UINT64_C(30000000);
        }
        report();
        ksceKernelDelayThread(2000000);
    }
    return 0;
}
int module_start(SceSize a, void *b) {
    if (a != 4 || !b || memcmp(b, ZV_HOST_ARGUMENT, 4)) return SCE_KERNEL_START_NO_RESIDENT;
    SceUID self = ksceKernelGetModuleIdByAddrForDebugger(0x10005, (void *)module_start);
    static SceUID modules[128];
    SceSize count = 128;
    if (self < 0 || ksceKernelGetModuleList(0x10005, 0x7fffffff, 1, modules, &count) < 0 || count >= 128)
        return SCE_KERNEL_START_FAILED;
    for (SceSize i = 0; i < count; ++i) if (modules[i] != self) {
        SceKernelModuleInfo info = {0}; info.size = sizeof info;
        if (ksceKernelGetModuleInfo(0x10005, modules[i], &info) >= 0 &&
            !strcmp(info.module_name, "ZeroVitaHost")) return SCE_KERNEL_START_NO_RESIDENT;
    }
    running = 1;
    worker = ksceKernelCreateThread("ZeroVita loader", host_main, 0x80, 0x2000, 0, 0, 0);
    if (worker < 0) return SCE_KERNEL_START_FAILED;
    if (ksceKernelStartThread(worker, 0, 0) < 0) {
        ksceKernelDeleteThread(worker); worker = -1; return SCE_KERNEL_START_FAILED;
    }
    return SCE_KERNEL_START_SUCCESS;
}
int module_stop(SceSize a, void *b) {
    (void)a; (void)b;
    running = 0;
    SceUInt timeout = 3000000;
    if (worker >= 0 && ksceKernelWaitThreadEnd(worker, 0, &timeout) < 0) return SCE_KERNEL_STOP_FAIL;
    if (worker >= 0) ksceKernelDeleteThread(worker);
    worker = -1;
    return SCE_KERNEL_STOP_SUCCESS;
}
int _start(SceSize a, void *b) __attribute__((weak, alias("module_start")));
