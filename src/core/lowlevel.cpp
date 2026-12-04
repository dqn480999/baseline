#include "core/lowlevel.hpp"

#include <array>
#include <cstring>
#include <string>

#include <intrin.h>

#include "core/text.hpp"

namespace baseline {

CpuInfo cpu_info() {
    CpuInfo info;
    int registers[4]{};

    __cpuid(registers, 0);
    std::array<char, 13> vendor{};
    std::memcpy(vendor.data(), &registers[1], 4);
    std::memcpy(vendor.data() + 4, &registers[3], 4);
    std::memcpy(vendor.data() + 8, &registers[2], 4);
    info.vendor = text::from_ansi(vendor.data());

    __cpuid(registers, 1);
    info.stepping = static_cast<unsigned>(registers[0] & 0xF);
    const unsigned base_model = static_cast<unsigned>((registers[0] >> 4) & 0xF);
    const unsigned base_family = static_cast<unsigned>((registers[0] >> 8) & 0xF);
    const unsigned extended_model = static_cast<unsigned>((registers[0] >> 16) & 0xF);
    const unsigned extended_family = static_cast<unsigned>((registers[0] >> 20) & 0xFF);
    info.family = base_family == 0xF ? base_family + extended_family : base_family;
    info.model = (base_family == 0x6 || base_family == 0xF) ? (extended_model << 4) | base_model : base_model;
    info.sse2 = (registers[3] & (1 << 26)) != 0;
    info.aes = (registers[2] & (1 << 25)) != 0;
    info.avx = (registers[2] & (1 << 28)) != 0;
    info.fma = (registers[2] & (1 << 12)) != 0;

    __cpuidex(registers, 7, 0);
    info.bmi1 = (registers[1] & (1 << 3)) != 0;
    info.avx2 = (registers[1] & (1 << 5)) != 0;
    info.bmi2 = (registers[1] & (1 << 8)) != 0;

    __cpuid(registers, static_cast<int>(0x80000000));
    const unsigned maximum_extended = static_cast<unsigned>(registers[0]);
    if (maximum_extended >= 0x80000004) {
        std::array<char, 49> brand{};
        for (int leaf = 0; leaf < 3; ++leaf) {
            __cpuid(registers, 0x80000002 + leaf);
            std::memcpy(brand.data() + leaf * 16, registers, 16);
        }
        std::string value(brand.data());
        while (!value.empty() && value.front() == ' ') {
            value.erase(value.begin());
        }
        while (!value.empty() && value.back() == ' ') {
            value.pop_back();
        }
        info.brand = text::from_ansi(value);
    }
    return info;
}

std::uint64_t read_tsc() {
    unsigned low = 0;
    unsigned high = 0;
    __asm__ __volatile__("rdtsc" : "=a"(low), "=d"(high));
    return (static_cast<std::uint64_t>(high) << 32) | low;
}

void secure_wipe(void* data, std::size_t size) {
    if (data == nullptr || size == 0) {
        return;
    }
    auto* pointer = static_cast<unsigned char*>(data);
    __asm__ __volatile__("rep stosb" : "+D"(pointer), "+c"(size) : "a"(0) : "memory");
}

}
