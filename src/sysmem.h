/**
* @file sysmem.h
*
* @brief system memory tools
*/
#pragma once
#include <cstddef>


#if defined(_WIN32)
#include <windows.h>
#elif defined(__linux__)
#include <unistd.h>
#include <sys/sysinfo.h>
#elif defined(__APPLE__)
#include <unistd.h>
#include <sys/types.h>
#endif




inline size_t getTotalSystemMemory() {
#if defined(_WIN32)
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    GlobalMemoryStatusEx(&status);
    return status.ullTotalPhys;

#elif defined(__linux__)
    struct sysinfo info;
    sysinfo(&info);
    return info.totalram * info.mem_unit;

#elif defined(__APPLE__)
    int mib[] = { CTL_HW, HW_MEMSIZE };
    int64_t mem = 0;
    size_t len = sizeof(mem);
    sysctl(mib, 2, &mem, &len, NULL, 0);
    return mem;
#else
    return 0;
#endif
}


inline size_t getAvailableMemory() {
#if defined(_WIN32)
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    GlobalMemoryStatusEx(&status);
    return status.ullAvailPhys;

#elif defined(__linux__)
    struct sysinfo info;
    sysinfo(&info);
    return info.freeram * info.mem_unit;

#elif defined(__APPLE__)
    vm_size_t page_size;
    mach_port_t mach_port;
    mach_msg_type_number_t count;
    vm_statistics64_data_t vm_stats;

    mach_port = mach_host_self();
    count = sizeof(vm_stats) / sizeof(natural_t);
    if (host_page_size(mach_port, &page_size) == KERN_SUCCESS &&
        host_statistics64(mach_port, HOST_VM_INFO,
            (host_info64_t)&vm_stats, &count) == KERN_SUCCESS) {
        return vm_stats.free_count * page_size;
    }
    return 0;
#else
    return 0;
#endif
}