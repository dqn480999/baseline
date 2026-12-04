#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace baseline {

struct CpuInfo {
    std::wstring vendor;
    std::wstring brand;
    unsigned family{0};
    unsigned model{0};
    unsigned stepping{0};
    bool sse2{false};
    bool avx{false};
    bool avx2{false};
    bool aes{false};
    bool fma{false};
    bool bmi1{false};
    bool bmi2{false};
};

CpuInfo cpu_info();
std::uint64_t read_tsc();
void secure_wipe(void* data, std::size_t size);

}
