// Temperatures for the PS5 debug overlay; see ps5_temps.h and ps5/tempd/main.c.

#include "ps5_temps.h"
#include "ps5_pad.h"

#include <tempd_elf.h> // g_tempdElf, g_tempdElf_len: made by build-title.sh

#include <os/logger.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>

extern "C" int sceKernelGetCpuTemperature(int* temp);
extern "C" int sceKernelGetSocSensorTemperature(int sensor, int* temp);

namespace
{
constexpr uint16_t ElfLoaderPort = 9021;
constexpr uint16_t TempdPort = 9033; // ps5/tempd/main.c

std::atomic<int> g_cpu{ -1 };
std::atomic<int> g_soc{ -1 };
std::once_flag g_startOnce;

int ConnectLocal(uint16_t port)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
        return -1;

    int on = 1;
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
    timeval timeout{ 0, 500 * 1000 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port);
    if (connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0)
    {
        close(fd);
        return -1;
    }
    return fd;
}

bool SendHelperPayload()
{
    int fd = ConnectLocal(ElfLoaderPort);
    if (fd < 0)
        return false;

    size_t sent = 0;
    while (sent < g_tempdElf_len)
    {
        ssize_t n = send(fd, g_tempdElf + sent, g_tempdElf_len - sent, 0);
        if (n <= 0)
            break;
        sent += size_t(n);
    }
    close(fd);
    return sent == g_tempdElf_len;
}

bool AskHelper(int fd, int* cpu, int* soc)
{
    char request = 'T';
    if (send(fd, &request, 1, 0) != 1)
        return false;

    char line[32]{};
    size_t len = 0;
    while (len < sizeof(line) - 1)
    {
        ssize_t n = recv(fd, line + len, 1, 0);
        if (n != 1)
            return false;
        if (line[len++] == '\n')
            break;
    }
    return std::sscanf(line, "%d %d", cpu, soc) == 2;
}

void Worker()
{
    using clock = std::chrono::steady_clock;
    int helper = -1;
    auto lastSend = clock::now() - std::chrono::hours(1);
    bool logged = false;

    for (;;)
    {
        if (!PS5Pad_DebugOverlayEnabled())
        {
            if (helper >= 0)
            {
                close(helper); // the helper exits when its client goes
                helper = -1;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            continue;
        }

        int cpu = -1, soc = -1, t = 0;
        if (sceKernelGetCpuTemperature(&t) == 0)
            cpu = t;
        if (sceKernelGetSocSensorTemperature(0, &t) == 0)
            soc = t;

        if (cpu < 0 || soc < 0)
        {
            if (helper < 0)
                helper = ConnectLocal(TempdPort);

            if (helper < 0 && clock::now() - lastSend >= std::chrono::seconds(10))
            {
                lastSend = clock::now();
                bool sent = SendHelperPayload();
                LOGFN("Temperature helper sent to elfldr: {}", sent ? "yes" : "no (elfldr not on 9021?)");
                for (int i = 0; i < 10 && helper < 0; i++)
                {
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                    helper = ConnectLocal(TempdPort);
                }
            }

            int helperCpu = -1, helperSoc = -1;
            if (helper >= 0 && AskHelper(helper, &helperCpu, &helperSoc))
            {
                if (cpu < 0)
                    cpu = helperCpu;
                if (soc < 0)
                    soc = helperSoc;
            }
            else if (helper >= 0)
            {
                close(helper);
                helper = -1;
            }
        }

        g_cpu = cpu;
        g_soc = soc;

        if (!logged && (cpu >= 0 || soc >= 0))
        {
            logged = true;
            LOGFN("Temperatures: CPU {} C, SoC {} C", cpu, soc);
        }

        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}
}

void PS5Temps_Get(int* cpuCelsius, int* socCelsius)
{
    // The thread never exits, so it never runs thread-exit destructors.
    std::call_once(g_startOnce, [] { std::thread(Worker).detach(); });

    *cpuCelsius = g_cpu;
    *socCelsius = g_soc;
}
