#pragma once
// Single-application allocator. No hardware I/O; safe to execute as a dry run.
#include <cstdint>
#include <string>
#include <vector>

namespace singleapp {
constexpr uint32_t Sector = 0x1000;
constexpr uint32_t AppAlignment = 0x10000;
constexpr uint32_t FirstPartition = 0x9000;
struct Part {
    std::string label;
    uint8_t type, subtype;
    uint32_t offset, size, flags;
};
struct Request {
    std::string label;
    uint8_t type, subtype;
    uint32_t size, payloadSize, flags;
};
struct Plan {
    std::vector<Part> retained, released, allocated;
    uint32_t unused = 0;
};
bool buildPlan(uint32_t flashSize, const std::vector<Part>& current,
               const std::vector<std::string>& appOwnedData,
               const std::vector<Request>& incoming, Plan& result, std::string& error);
}
