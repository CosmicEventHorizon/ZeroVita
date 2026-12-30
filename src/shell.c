/* Runtime background-service supervisor, adapted from MIT-licensed
 * liambsulliva/tailvita-mcp tailnet/daemon/shell_module.c.
 * Budget hook offsets originate in GrapheneCt/LowMemMode. */
#include "host.h"
#include "state.h"
#include <psp2/appmgr.h>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/clib.h>
#include <psp2/kernel/modulemgr.h>
#include <psp2/kernel/threadmgr.h>
#include <taihen.h>
static SceUID budget_hook = -1, destroy_hook = -1, worker = -1;
static tai_hook_ref_t budget_ref, destroy_ref;
static volatile int running;
static int desired(void) { return !path_exists(STOP_PATH) && read_network() != 0; }
static void log_result(const char *label, int result) {
    char line[96];
    int n = sceClibSnprintf(line, sizeof line, "%llu %s %08x\n",
        (unsigned long long)sceKernelGetSystemTimeWide(), label, (unsigned)result);
    int f = sceIoOpen(DATA_DIR "/supervisor.log", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0666);
    if (f >= 0) { sceIoWrite(f, line, n); sceIoClose(f); }
}
static int budget_check(void *a, int b, int c) {
    int rc = TAI_CONTINUE(int, budget_ref, a, b, c);
    return desired() ? 0 : rc;
}
static int destroy_app(const char *name) {
    if (name && sceClibStrncmp(name, ZV_SERVICE_ID, sizeof ZV_SERVICE_ID) == 0 && desired()) return 0;
    return TAI_CONTINUE(int, destroy_ref, name);
}
static int copies(void) {
    static SceUID ids[256];
    SceSize count = 256;
    int found = 0;
    if (sceKernelGetModuleList(0xff, ids, &count) < 0 || count > 256) return 2;
    for (SceSize i = 0; i < count; ++i) {
        SceKernelModuleInfo m; sceClibMemset(&m, 0, sizeof m); m.size = sizeof m;
        if (sceKernelGetModuleInfo(ids[i], &m) >= 0 && !sceClibStrncmp(m.module_name, "ZeroVitaShell", sizeof m.module_name)) ++found;
    }
    return found;
}
static int supervise(SceSize a, void *b) {
    (void)a; (void)b;
    uint64_t missing_since = 0, next_start = 0;
    unsigned backoff = 15;
    int previous = -1;
    while (running) {
        sceKernelDelayThread(1000000);
        if (!running) break;
        int asked = path_exists(ZV_HOST_START);
        if (asked) sceIoRemove(ZV_HOST_START);
        if (!desired()) { missing_since = next_start = 0; backoff = 15; continue; }
        SceUID pid = -1;
        int rc = sceAppMgrGetIdByName(&pid, ZV_SERVICE_ID);
        int alive = rc >= 0 && pid > 0;
        if (alive != previous) { log_result(alive ? "service-pid" : "service-missing", alive ? pid : rc); previous = alive; }
        uint64_t now = sceKernelGetSystemTimeWide();
        if (alive) { missing_since = 0; backoff = 15; continue; }
        if (!missing_since) missing_since = now;
        if (!asked && (now - missing_since < UINT64_C(15000000) || now < next_start)) continue;
        if (!desired()) continue;
        rc = sceAppMgrLaunchAppByName2ForShell(ZV_SERVICE_ID, 0, 0);
        log_result("launch", rc);
        next_start = sceKernelGetSystemTimeWide() + (uint64_t)backoff * 1000000;
        if (backoff < 120) backoff *= 2;
    }
    return 0;
}
int module_start(SceSize a, const void *b) {
    (void)a; (void)b;
    if (copies() > 1) return SCE_KERNEL_START_NO_RESIDENT;
    tai_module_info_t info; sceClibMemset(&info, 0, sizeof info); info.size = sizeof info;
    int rc = taiGetModuleInfo("SceShell", &info);
    if (rc < 0) return SCE_KERNEL_START_FAILED;
    unsigned offset;
    switch (info.module_nid) {
    case 0x0552F692: offset = 0x27246e; break;
    case 0x5549BF1F: case 0x34B4D82E: case 0x12DAC0F3: offset = 0x272526; break;
    default: log_result("unsupported-shell", info.module_nid); return SCE_KERNEL_START_FAILED;
    }
    budget_hook = taiHookFunctionOffset(&budget_ref, info.modid, 0, offset, 1, budget_check);
    if (budget_hook < 0) return SCE_KERNEL_START_FAILED;
    destroy_hook = taiHookFunctionImport(&destroy_ref, "SceShell", TAI_ANY_LIBRARY, 0x4570DC15, destroy_app);
    if (destroy_hook < 0) { taiHookRelease(budget_hook, budget_ref); budget_hook = -1; return SCE_KERNEL_START_FAILED; }
    running = 1;
    worker = sceKernelCreateThread("ZeroVita watchdog", supervise, 0x10000100, 0x4000, 0, 0, 0);
    rc = worker < 0 ? worker : sceKernelStartThread(worker, 0, 0);
    if (rc < 0) {
        running = 0;
        if (worker >= 0) sceKernelDeleteThread(worker);
        worker = -1;
        taiHookRelease(destroy_hook, destroy_ref); destroy_hook = -1;
        taiHookRelease(budget_hook, budget_ref); budget_hook = -1;
        return SCE_KERNEL_START_FAILED;
    }
    write_file(ZV_SHELL_READY, "2", 1);
    log_result("ready", info.module_nid);
    return SCE_KERNEL_START_SUCCESS;
}
int module_stop(SceSize a, const void *b) {
    (void)a; (void)b;
    running = 0;
    SceUInt timeout = 3000000;
    if (worker >= 0 && sceKernelWaitThreadEnd(worker, 0, &timeout) < 0) return SCE_KERNEL_STOP_FAIL;
    if (worker >= 0) sceKernelDeleteThread(worker);
    worker = -1;
    if (destroy_hook >= 0) taiHookRelease(destroy_hook, destroy_ref);
    if (budget_hook >= 0) taiHookRelease(budget_hook, budget_ref);
    destroy_hook = budget_hook = -1;
    sceIoRemove(ZV_SHELL_READY);
    return SCE_KERNEL_STOP_SUCCESS;
}
int _start(SceSize a, const void *b) __attribute__((weak, alias("module_start")));
