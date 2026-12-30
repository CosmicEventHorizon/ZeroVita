#include "state.h"
#include "ZeroTierSockets.h"
#include "ZeroTierOne.h"

#include <cstring>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/net/net.h>
#include <psp2/sysmodule.h>

extern "C" {
unsigned int _newlib_heap_size_user = 4 * 1024 * 1024;
// network_init owns SceNet's arena. POSIX sockets must not initialize it
// again or start NetCtl, which this service does not use.
int __wrap__vita_net_init(void) { return 0; }
}

int forward_bridge(int overlay, bool (*active)());
static Status state{};
static uint64_t next_report;
static volatile int relaying;
struct RelayTask { SceUID thread = -1; int socket = -1; volatile int active = 0; };
static RelayTask relays[4];

static bool relay_active() { return __atomic_load_n(&relaying, __ATOMIC_ACQUIRE) != 0; }
static int relay_main(SceSize size, void *args) {
    (void)size;
    RelayTask *task = *static_cast<RelayTask **>(args);
    forward_bridge(task->socket, relay_active);
    zts_bsd_close(task->socket);
    __atomic_store_n(&task->active, 0, __ATOMIC_RELEASE);
    return sceKernelExitThread(0);
}
static bool start_relay(int socket) {
    for (auto &task : relays) {
        if (__atomic_load_n(&task.active, __ATOMIC_ACQUIRE)) continue;
        if (task.thread >= 0) {
            SceUInt timeout = 1000;
            if (sceKernelWaitThreadEnd(task.thread, nullptr, &timeout) < 0) continue;
            sceKernelDeleteThread(task.thread);
            task.thread = -1;
        }
        task.socket = socket;
        task.active = 1;
        task.thread = sceKernelCreateThread("ZeroVita relay", relay_main, 0x10000100, 0x10000, 0, 0, nullptr);
        RelayTask *argument = &task;
        if (task.thread >= 0 && sceKernelStartThread(task.thread, sizeof argument, &argument) >= 0) return true;
        if (task.thread >= 0) sceKernelDeleteThread(task.thread);
        task.thread = -1;
        task.active = 0;
        return false;
    }
    return false;
}
static void stop_relays() {
    __atomic_store_n(&relaying, 0, __ATOMIC_RELEASE);
    for (auto &task : relays) if (task.thread >= 0) {
        sceKernelWaitThreadEnd(task.thread, nullptr, nullptr);
        sceKernelDeleteThread(task.thread);
        task.thread = -1;
    }
}

static void report(Phase phase, int error = 0) {
    uint64_t now = sceKernelGetSystemTimeWide();
    if (state.phase == phase && state.error == error && now < next_report) return;
    state.phase = phase;
    state.error = error;
    state.updated = now;
    write_file(STATUS_PATH, &state, sizeof state);
    next_report = now + 2000000;
}

static bool serving() {
    static uint64_t next_check;
    static bool stop;
    uint64_t now = sceKernelGetSystemTimeWide();
    if (now >= next_check) {
        stop = path_exists(STOP_PATH);
        next_check = now + 250000;
        if (!stop) {
            sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
            if (state.phase == CONNECTED) report(CONNECTED);
        }
    }
    return !stop;
}

static int network_init() {
    static unsigned char arena[256 * 1024] __attribute__((aligned(8)));
    int rc = sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
    if (rc < 0) return rc;
    rc = sceNetShowNetstat();
    if (rc == (int)SCE_NET_ERROR_ENOTINIT) {
        SceNetInitParam param = {arena, sizeof arena, 0};
        rc = sceNetInit(&param);
    }
    return rc == (int)SCE_NET_ERROR_EALREADY ? 0 : rc;
}

static Phase network_phase() {
    state.ip[0] = '\0';
    state.node = zts_node_get_id();
    switch (zts_net_get_status(state.network)) {
        case ZT_NETWORK_STATUS_ACCESS_DENIED: return AUTHORIZE;
        case ZT_NETWORK_STATUS_NOT_FOUND: return NETWORK_NOT_FOUND;
        case ZT_NETWORK_STATUS_CLIENT_TOO_OLD: return UPDATE_REQUIRED;
        case ZT_NETWORK_STATUS_AUTHENTICATION_REQUIRED: return LOGIN_REQUIRED;
        case ZT_NETWORK_STATUS_OK: {
            char address[ZTS_IP_MAX_STR_LEN] = {};
            if (zts_addr_get_str(state.network, ZTS_AF_INET, address, sizeof address)
                != ZTS_ERR_OK) return NO_IPV4;
            memcpy(state.ip, address, sizeof state.ip - 1);
            return zts_net_transport_is_ready(state.network) ? CONNECTED : CONNECTING;
        }
        default: return CONNECTING;
    }
}

static int open_listener() {
    int fd = zts_bsd_socket(ZTS_AF_INET, ZTS_SOCK_STREAM, 0);
    if (fd < 0) return fd;
    int rc = zts_bind(fd, "0.0.0.0", 1348);
    if (rc >= 0) rc = zts_bsd_listen(fd, 4);
    if (rc >= 0) return fd;
    zts_bsd_close(fd);
    return rc;
}

static void run_network() {
    __atomic_store_n(&relaying, 1, __ATOMIC_RELEASE);
    int listener = -1;
    while (serving()) {
        Phase phase = network_phase();
        if (phase != CONNECTED) {
            if (listener >= 0) zts_bsd_close(listener);
            listener = -1;
            report(phase);
            sceKernelDelayThread(500000);
            continue;
        }
        if (listener < 0) listener = open_listener();
        if (listener < 0) {
            report(RELAY_ERROR, listener);
            sceKernelDelayThread(1000000);
            continue;
        }
        report(CONNECTED);
        zts_fd_set ready;
        ZTS_FD_ZERO(&ready);
        ZTS_FD_SET(listener, &ready);
        zts_timeval timeout = {0, 500000};
        int selected = zts_bsd_select(listener + 1, &ready, nullptr, nullptr, &timeout);
        if (selected < 0) {
            zts_bsd_close(listener);
            listener = -1;
            continue;
        }
        if (selected > 0 && ZTS_FD_ISSET(listener, &ready)) {
            int peer = zts_bsd_accept(listener, nullptr, nullptr);
            if (peer >= 0 && !start_relay(peer)) zts_bsd_close(peer);
        }
    }
    if (listener >= 0) zts_bsd_close(listener);
    stop_relays();
}

int main() {
    state.network = read_network();
    if (!state.network || path_exists(STOP_PATH)) return 0;

    report(STARTING);
    int rc = network_init();
    if (rc >= 0) {
        rc = zts_init_from_storage(DATA_DIR);
    }
    if (rc >= 0) {
        zts_init_allow_net_cache(1);
        zts_init_allow_peer_cache(1);
        zts_init_set_port(9993);
        rc = zts_node_start();
        if (rc == ZTS_ERR_OK) {
            // Join as soon as libzt creates the node. The controller and peers
            // can come online after the join is queued.
            const uint64_t deadline = sceKernelGetSystemTimeWide() + UINT64_C(180000000);
            while (serving()) {
                const uint64_t node = zts_node_get_id();
                if (node && node < (UINT64_C(1) << 40)) {
                    rc = zts_net_join(state.network);
                    if (rc == ZTS_ERR_OK) run_network();
                    break;
                }
                if (sceKernelGetSystemTimeWide() >= deadline) {
                    rc = ZTS_ERR_SERVICE;
                    break;
                }
                report(CONNECTING);
                sceKernelDelayThread(500000);
            }
            zts_node_stop();
        }
    }
    state.ip[0] = '\0';
    report(rc < 0 ? FAILED : STOPPED, rc);
    sceKernelExitProcess(rc < 0);
    return 0;
}
