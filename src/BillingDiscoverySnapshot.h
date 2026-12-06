#pragma once
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>
namespace dvbstreamer5::billing {
struct Viewer {
    std::string identity, channel, protocol; // internal only; never serialized
    std::uint64_t connections=0;
    std::chrono::steady_clock::time_point started{}, last{};
};
struct Snapshot {
    std::vector<std::string> active;
    std::vector<Viewer> viewers;
};
inline constexpr std::size_t kMaxRows=20000;
}
