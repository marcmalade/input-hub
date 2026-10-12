#pragma once
#include "inputhub/core/signal.hpp"
#include <span>
#include <vector>

namespace inputhub {
struct OscArgument {
    char tag{};
    Value value{0.0};
};
struct OscMessage {
    std::string address;
    std::vector<OscArgument> arguments;
    std::uint64_t bundle_timetag{1}; // NTP fixed point, 1 means immediate
    Timestamp received{}; // common monotonic clock; not the NTP wall clock
};
// OSC 1.0 message/bundle decoder. Malformed datagrams are rejected atomically.
bool parse_osc(std::span<const std::byte> datagram, Timestamp received,
               std::vector<OscMessage>& output, std::string& error);
// Injective conversion of any OSC address byte sequence to a valid /ih/v1/ suffix.
std::string osc_path_suffix(std::string_view address);
}
