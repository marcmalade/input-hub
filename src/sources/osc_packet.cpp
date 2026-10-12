#include "inputhub/sources/osc_packet.hpp"
#include <bit>
#include <cstring>
#include <limits>

namespace inputhub {
namespace {
struct Cursor {
    std::span<const std::byte> bytes;
    std::size_t position{};
    bool word(std::uint32_t& value) {
        if (bytes.size() - position < 4) return false;
        value = 0;
        for (int i = 0; i < 4; ++i) value = (value << 8) | std::to_integer<std::uint8_t>(bytes[position++]);
        return true;
    }
    bool qword(std::uint64_t& value) {
        std::uint32_t high{}, low{};
        if (!word(high) || !word(low)) return false;
        value = (static_cast<std::uint64_t>(high) << 32) | low;
        return true;
    }
    bool string(std::string& value) {
        const auto start = position;
        while (position < bytes.size() && bytes[position] != std::byte{0}) ++position;
        if (position == bytes.size()) return false;
        value.assign(reinterpret_cast<const char*>(bytes.data() + start), position - start);
        ++position;
        const auto aligned = (position + 3) & ~std::size_t{3};
        if (aligned > bytes.size()) return false;
        for (; position < aligned; ++position) if (bytes[position] != std::byte{0}) return false;
        return true;
    }
    bool blob(std::string& value) {
        std::uint32_t size{};
        if (!word(size) || size > bytes.size() - position) return false;
        value.assign(reinterpret_cast<const char*>(bytes.data() + position), size);
        position += size;
        const auto aligned = (position + 3) & ~std::size_t{3};
        if (aligned > bytes.size()) return false;
        for (; position < aligned; ++position) if (bytes[position] != std::byte{0}) return false;
        return true;
    }
};
bool decode(std::span<const std::byte> packet, Timestamp time, std::uint64_t tag,
            unsigned depth, std::vector<OscMessage>& output, std::string& error) {
    if (depth > 8 || packet.size() < 4 || packet.size() > 65507) { error = "OSC packet size/depth invalid"; return false; }
    Cursor cursor{packet};
    std::string address;
    if (!cursor.string(address)) { error = "OSC address truncated"; return false; }
    if (address == "#bundle") {
        std::uint64_t bundle_time{};
        if (!cursor.qword(bundle_time)) { error = "OSC bundle timetag truncated"; return false; }
        while (cursor.position < packet.size()) {
            std::uint32_t size{};
            if (!cursor.word(size) || !size || size % 4 || size > packet.size() - cursor.position) {
                error = "OSC bundle element invalid"; return false;
            }
            if (!decode(packet.subspan(cursor.position, size), time, bundle_time, depth + 1, output, error)) return false;
            cursor.position += size;
        }
        return true;
    }
    if (address.empty() || address[0] != '/' || address.find('\0') != std::string::npos) {
        error = "OSC address invalid"; return false;
    }
    std::string tags;
    if (!cursor.string(tags) || tags.empty() || tags.front() != ',') { error = "OSC type tags invalid"; return false; }
    OscMessage message{std::move(address), {}, tag, time};
    message.arguments.reserve(tags.size() - 1);
    for (std::size_t i = 1; i < tags.size(); ++i) {
        const char type = tags[i];
        std::uint32_t word{}; std::uint64_t qword{}; std::string content;
        switch (type) {
        case 'i':
            if (!cursor.word(word)) { error = "OSC int32 truncated"; return false; }
            message.arguments.push_back({type, static_cast<std::int64_t>(static_cast<std::int32_t>(word))}); break;
        case 'h':
            if (!cursor.qword(qword)) { error = "OSC int64 truncated"; return false; }
            message.arguments.push_back({type, static_cast<std::int64_t>(qword)}); break;
        case 'f':
            if (!cursor.word(word)) { error = "OSC float truncated"; return false; }
            { const auto value = static_cast<double>(std::bit_cast<float>(word));
              if (!std::isfinite(value)) { error = "OSC float not finite"; return false; }
              message.arguments.push_back({type, value}); } break;
        case 'd':
            if (!cursor.qword(qword)) { error = "OSC double truncated"; return false; }
            { const auto value = std::bit_cast<double>(qword);
              if (!std::isfinite(value)) { error = "OSC double not finite"; return false; }
              message.arguments.push_back({type, value}); } break;
        case 's': case 'S': case 'b':
            if (!(type == 'b' ? cursor.blob(content) : cursor.string(content))) {
                error = "OSC text/blob truncated"; return false;
            }
            message.arguments.push_back({type, std::make_shared<const std::string>(std::move(content))}); break;
        case 'T': message.arguments.push_back({type, true}); break;
        case 'F': message.arguments.push_back({type, false}); break;
        case 'I': message.arguments.push_back({type, std::int64_t{1}}); break;
        default: error = "Unsupported OSC type tag"; return false;
        }
    }
    if (cursor.position != packet.size()) { error = "OSC trailing bytes"; return false; }
    output.push_back(std::move(message));
    return true;
}
}
bool parse_osc(std::span<const std::byte> datagram, Timestamp received,
               std::vector<OscMessage>& output, std::string& error) {
    output.clear(); error.clear();
    if (!decode(datagram, received, 1, 0, output, error)) { output.clear(); return false; }
    return true;
}
std::string osc_path_suffix(std::string_view address) {
    constexpr char hex[] = "0123456789abcdef";
    std::string path;
    for (const unsigned char byte : address) {
        if ((byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '-') {
            path.push_back(static_cast<char>(byte));
        } else {
            path += '_'; path += hex[byte >> 4]; path += hex[byte & 15];
        }
    }
    return path;
}
}
