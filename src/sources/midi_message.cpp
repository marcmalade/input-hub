#include "inputhub/sources/midi_message.hpp"

namespace inputhub {
MidiMessage decode_midi(std::uint32_t raw, Timestamp time, std::uint32_t driver_ms) noexcept {
    const auto status = static_cast<std::uint8_t>(raw & 0xff);
    MidiMessage result{MidiKind::Unsupported, raw, static_cast<std::uint8_t>(status & 0x0f),
        static_cast<std::uint8_t>((raw >> 8) & 0x7f), static_cast<std::uint8_t>((raw >> 16) & 0x7f),
        0, time, driver_ms};
    switch (status & 0xf0) {
    case 0x80: result.kind = MidiKind::NoteOff; break;
    case 0x90: result.kind = result.value ? MidiKind::NoteOn : MidiKind::NoteOff; break;
    case 0xa0: result.kind = MidiKind::PolyAftertouch; break;
    case 0xb0: result.kind = MidiKind::ControlChange; break;
    case 0xc0: result.kind = MidiKind::ProgramChange; result.value = result.number; break;
    case 0xd0: result.kind = MidiKind::ChannelAftertouch; result.value = result.number; break;
    case 0xe0: result.kind = MidiKind::PitchBend;
        result.pitch_bend = static_cast<std::int16_t>((static_cast<int>(result.value) << 7) | result.number) - 8192;
        break;
    default: break;
    }
    if (status < 0x80 || status >= 0xf0) result.kind = MidiKind::Unsupported;
    return result;
}
}
