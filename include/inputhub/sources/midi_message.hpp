#pragma once
#include "inputhub/core/signal.hpp"

namespace inputhub {
enum class MidiKind { NoteOn, NoteOff, ControlChange, PitchBend, PolyAftertouch,
                      ChannelAftertouch, ProgramChange, Unsupported };
struct MidiMessage {
    MidiKind kind{MidiKind::Unsupported};
    std::uint32_t raw{};
    std::uint8_t channel{}, number{}, value{};
    std::int16_t pitch_bend{}; // centered -8192..8191
    Timestamp received{};
    std::uint32_t driver_milliseconds{};
};
MidiMessage decode_midi(std::uint32_t raw, Timestamp received, std::uint32_t driver_ms = 0) noexcept;
}
