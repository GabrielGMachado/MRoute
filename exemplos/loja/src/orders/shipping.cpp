#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace {
// Frete base em centavos pelo primeiro dígito do CEP.
constexpr std::array<int64_t, 10> base = {1200, 1400, 1600, 1600, 2200, 2400, 2800, 2600, 2000, 2100};
}

extern "C" int64_t shipping_cost(const char *zip, size_t zip_len, int64_t units) {
    std::string_view z(zip, zip_len);
    int region = !z.empty() && z[0] >= '0' && z[0] <= '9' ? z[0] - '0' : 9;
    int64_t extra = units > 1 ? (units - 1) * 150 : 0;
    return base[region] + extra;
}
