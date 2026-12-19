#include "infinit_llm.h"
#include "device_caps.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <unistd.h>
#include <sys/sysinfo.h>
#endif

namespace {

struct Caps {
    long long total_ram_mb = 0;
    long long avail_ram_mb = 0;
    int cpu_cores = 1;
    bool vulkan = false;
};

bool has_vulkan_runtime() {
#if defined(INFINIT_LLM_VULKAN)
    // The build was compiled with the Vulkan backend.  A runtime device is
    // checked best-effort; an installed loader without a GPU is still not a
    // usable backend for the model.
  #if defined(_WIN32)
    wchar_t path[MAX_PATH] = {};
    return GetModuleHandleW(L"vulkan-1.dll") != nullptr &&
           SearchPathW(nullptr, L"vulkan-1.dll", nullptr, MAX_PATH, path, nullptr) > 0;
  #else
    return access("/dev/dri", F_OK) == 0 ||
           access("/usr/share/vulkan/icd.d", F_OK) == 0 ||
           access("/etc/vulkan/icd.d", F_OK) == 0;
  #endif
#else
    return false;
#endif
}

Caps read_caps() {
    Caps caps;
    caps.cpu_cores = static_cast<int>(std::thread::hardware_concurrency());
    if (caps.cpu_cores < 1) caps.cpu_cores = 1;

#if defined(_WIN32)
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    if (GlobalMemoryStatusEx(&status)) {
        caps.total_ram_mb = static_cast<long long>(status.ullTotalPhys / (1024ULL * 1024ULL));
        caps.avail_ram_mb = static_cast<long long>(status.ullAvailPhys / (1024ULL * 1024ULL));
    }
#else
    // /proc/meminfo works on Linux and Android and reports the values the
    // kernel is willing to hand out, not just the physical total.
    FILE* file = std::fopen("/proc/meminfo", "r");
    if (file != nullptr) {
        char line[256];
        while (std::fgets(line, sizeof(line), file) != nullptr) {
            long long kb = 0;
            if (std::sscanf(line, "MemTotal: %lld kB", &kb) == 1) {
                caps.total_ram_mb = kb / 1024;
            } else if (std::sscanf(line, "MemAvailable: %lld kB", &kb) == 1) {
                caps.avail_ram_mb = kb / 1024;
            }
        }
        std::fclose(file);
    }
    if (caps.total_ram_mb <= 0) {
        const long pages = sysconf(_SC_PHYS_PAGES);
        const long page_size = sysconf(_SC_PAGE_SIZE);
        if (pages > 0 && page_size > 0) {
            caps.total_ram_mb = static_cast<long long>(
                (static_cast<long long>(pages) * page_size) / (1024LL * 1024LL));
        }
    }
    if (caps.avail_ram_mb <= 0 && caps.total_ram_mb > 0) {
        // Fall back to free physical memory when MemAvailable is unavailable
        // (older kernels).  It is a conservative lower bound.
        const long free_pages = sysconf(_SC_AVPHYS_PAGES);
        const long page_size = sysconf(_SC_PAGE_SIZE);
        if (free_pages > 0 && page_size > 0) {
            caps.avail_ram_mb = static_cast<long long>(
                (static_cast<long long>(free_pages) * page_size) / (1024LL * 1024LL));
        }
    }
#endif
    caps.vulkan = has_vulkan_runtime();
    return caps;
}

}  // namespace

extern "C" char* infinit_llm_device_caps_json(void) {
    try {
        const Caps caps = read_caps();
        char buffer[256];
        std::snprintf(
            buffer,
            sizeof(buffer),
            "{\"total_ram_mb\":%lld,\"avail_ram_mb\":%lld,"
            "\"cpu_cores\":%d,\"vulkan\":%s}",
            caps.total_ram_mb,
            caps.avail_ram_mb,
            caps.cpu_cores,
            caps.vulkan ? "true" : "false");
        const size_t size = std::strlen(buffer) + 1;
        char* out = static_cast<char*>(std::malloc(size));
        if (out == nullptr) return nullptr;
        std::memcpy(out, buffer, size);
        return out;
    } catch (...) {
        return nullptr;
    }
}

extern "C" void infinit_llm_free_string(char* ptr) {
    std::free(ptr);
}
