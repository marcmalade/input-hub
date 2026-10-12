#include "inputhub/sources/osc_packet.hpp"
#include "inputhub/sources/osc_source.hpp"
#include "inputhub/sources/midi_message.hpp"
#include "inputhub/sources/midi_source.hpp"
#include "inputhub/sources/gamepad_source.hpp"
#ifdef INPUTHUB_HAS_LEAP_LEGACY
#include "inputhub/sources/leap_legacy_gesture_source.hpp"
#endif
#include "inputhub/sources/video_source.hpp"
#include "inputhub/sources/audio_source.hpp"
#ifdef INPUTHUB_HAS_LEAP_ORION
#include "inputhub/sources/leap_orion_source.hpp"
#endif
#include "inputhub/sources/synthetic.hpp"
#include <QGuiApplication>
#include <QHostAddress>
#include <QUdpSocket>
#include <QLibrary>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <set>
#ifdef _WIN32
#define NOMINMAX
#include <Windows.h>
#include <mmsystem.h>
#endif

using namespace inputhub;
using namespace std::chrono_literals;
void require(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
template<class F> void eventually(F predicate, std::chrono::milliseconds limit = 2s) {
    const auto until = std::chrono::steady_clock::now() + limit;
    while (!predicate()) {
        QCoreApplication::processEvents();
        if (std::chrono::steady_clock::now() > until) throw std::runtime_error("acquisition condition timed out");
        std::this_thread::sleep_for(2ms);
    }
}
void osc_string(std::vector<std::byte>& bytes, std::string_view value) {
    for (char ch : value) bytes.push_back(static_cast<std::byte>(ch));
    bytes.push_back(std::byte{0});
    while (bytes.size() % 4) bytes.push_back(std::byte{0});
}
void osc_word(std::vector<std::byte>& bytes, std::uint32_t value) {
    for (int shift = 24; shift >= 0; shift -= 8) bytes.push_back(static_cast<std::byte>((value >> shift) & 255));
}
std::vector<std::byte> osc_message(std::string_view address, std::string_view tags, std::uint32_t word) {
    std::vector<std::byte> result;
    osc_string(result, address); osc_string(result, tags);
    if (tags == ",f" || tags == ",i") osc_word(result, word);
    return result;
}
void parser_tests() {
    auto message = osc_message("/accel/X", ",f", std::bit_cast<std::uint32_t>(0.5f));
    std::vector<OscMessage> parsed; std::string error;
    require(parse_osc(message, 123, parsed, error), "float message rejected");
    require(parsed.size() == 1 && parsed[0].address == "/accel/X" && parsed[0].received == 123, "OSC address/time lost");
    require(std::get<double>(parsed[0].arguments[0].value) == 0.5, "OSC float wrong");
    auto other = osc_message("/accel/x", ",T", 0);
    require(parse_osc(other, 124, parsed, error) && std::get<bool>(parsed[0].arguments[0].value), "OSC boolean wrong");
    require(osc_path_suffix("/accel/X") != osc_path_suffix("/accel/x"), "OSC path collision");
    require(osc_path_suffix("/a//b") != osc_path_suffix("/a/b"), "OSC slash collision");
    std::vector<std::byte> bundle;
    osc_string(bundle, "#bundle"); osc_word(bundle, 0); osc_word(bundle, 99);
    osc_word(bundle, static_cast<std::uint32_t>(message.size()));
    bundle.insert(bundle.end(), message.begin(), message.end());
    require(parse_osc(bundle, 200, parsed, error) && parsed.size() == 1 && parsed[0].bundle_timetag == 99, "OSC bundle wrong");
    bundle.pop_back();
    require(!parse_osc(bundle, 200, parsed, error) && parsed.empty(), "Malformed bundle accepted");
    message[message.size()-1] = std::byte{0};
    auto invalid = osc_message("/any", ",z", 0);
    require(!parse_osc(invalid, 200, parsed, error), "Unknown OSC tag accepted");
    auto trigger = osc_message("/bang", ",I", 0);
    require(parse_osc(trigger, 201, parsed, error) && parsed[0].arguments[0].tag == 'I', "OSC impulse lost");
}
void midi_tests() {
    const auto note = decode_midi(0x00407f90, 123, 25);
    require(note.kind == MidiKind::NoteOn && note.number == 127 && note.value == 64 && note.channel == 0, "Note On incorrect");
    require(note.raw == 0x00407f90 && note.received == 123 && note.driver_milliseconds == 25, "MIDI raw/time lost");
    require(decode_midi(0x00013c90, 1).kind == MidiKind::NoteOn, "Velocity 1 not Note On");
    require(decode_midi(0x00003c90, 1).kind == MidiKind::NoteOff, "Velocity-zero Note On not Note Off");
    require(decode_midi(0x00403c80, 1).kind == MidiKind::NoteOff, "Note Off wrong");
    require(decode_midi(0x00404ab0, 1).kind == MidiKind::ControlChange, "CC wrong");
    require(decode_midi(0x000102e0, 1).kind == MidiKind::PitchBend, "Pitch bend wrong");
    require(decode_midi(0x00403ca0, 1).kind == MidiKind::PolyAftertouch, "Poly aftertouch wrong");
    require(decode_midi(0x000040d0, 1).kind == MidiKind::ChannelAftertouch, "Channel aftertouch wrong");
    require(decode_midi(0x000040c0, 1).kind == MidiKind::ProgramChange, "Program change wrong");
    require(decode_midi(0x000000f8, 1).kind == MidiKind::Unsupported, "System realtime misclassified");
}
#ifdef _WIN32
void midi_all_ports_probe() {
    const auto inputs = MidiSource::enumerate();
    Engine engine;
    MidiSource midi(engine.registry(), engine.create_channel("all_ports"));
    engine.start(); midi.start();
    eventually([&] { return midi.active_port_count() == inputs.size(); }, 5s);
    std::cout << "MIDI ALL PORTS opened=" << midi.active_port_count() << std::endl;
    unsigned tested = 0;
    std::set<std::string> received_ports;
    for (const auto& input : inputs) {
        if (input.name.find("Loopback") == std::string::npos) continue;
        for (UINT output_index = 0; output_index < midiOutGetNumDevs(); ++output_index) {
            MIDIOUTCAPSW caps{};
            if (midiOutGetDevCapsW(output_index, &caps, sizeof(caps)) != MMSYSERR_NOERROR) continue;
            char name[512]{};
            WideCharToMultiByte(CP_UTF8, 0, caps.szPname, -1, name, sizeof(name), nullptr, nullptr);
            if (input.name != name) continue;
            HMIDIOUT output{};
            require(midiOutOpen(&output, output_index, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR,
                "Matching MIDI loopback output unavailable");
            const auto cc_number = 74u + tested;
            const DWORD word = 0xB0u | (cc_number << 8) | (64u << 16);
            require(midiOutShortMsg(output, word) == MMSYSERR_NOERROR, "MIDI CC send failed");
            std::cout << "MIDI SENT output=" << output_index << " name=" << name
                      << " cc=" << cc_number << std::endl;
            const auto suffix = "/channel/0/cc/" + std::to_string(cc_number);
            std::string received_path;
            eventually([&] {
                for (const auto& signal : engine.registry().snapshot())
                    if (signal.descriptor.path.ends_with(suffix) && signal.sample.valid
                            && signal.sample.raw_value
                            && std::get<std::int64_t>(*signal.sample.raw_value) == word) {
                        received_path = signal.descriptor.path;
                        return true;
                    }
                return false;
            }, 5s);
            const auto port_root = received_path.substr(0, received_path.size() - suffix.size());
            bool native_time = false;
            for (const auto& signal : engine.registry().snapshot())
                if (signal.descriptor.path == port_root + "/driver_timestamp_ms")
                    native_time = signal.sample.valid
                        && std::get<std::int64_t>(signal.sample.value) >= 0
                        && signal.sample.timestamp > 0 && signal.sample.timestamp <= Clock::now();
            require(native_time, "Original MIDI driver time not retained");
            received_ports.insert(port_root);
            midiOutClose(output);
            ++tested;
            std::cout << "MIDI CC received at " << received_path << std::endl;
            break;
        }
    }
    require(tested >= 2, "Two independent MIDI loopback ports were not verified");
    require(received_ports.size() >= 2, "Loopback outputs did not reach distinct MIDI input ports");
    midi.stop(); engine.stop();
    std::cout << "PASS multiport MIDI input and independent CC paths" << std::endl;
}
void live_controllers_probe(bool gamepad_only = false) {
    Engine engine;
    GamepadSource gamepad(engine.registry(), engine.create_channel("physical_gamepad"));
#ifdef INPUTHUB_HAS_LEAP_LEGACY
    LeapLegacyGestureSource gestures(engine.registry(), engine.create_channel("physical_gestures"));
#endif
    engine.start(); gamepad.start();
#ifdef INPUTHUB_HAS_LEAP_LEGACY
    gestures.start();
#endif
    try { eventually([&] { return gamepad.status().connected; }, 10s); }
    catch (...) { std::cout << "GAMEPAD status=" << gamepad.status().error << std::endl; throw; }
    std::cout << (gamepad_only ? "READY: PRESS AND RELEASE GAMEPAD BUTTONS"
                            : "READY: PRESS A GAMEPAD BUTTON AND SWIPE ABOVE THE LEAP") << std::endl;
    bool button_event = false, gesture_event = false;
    const auto end = std::chrono::steady_clock::now() + 60s;
    while (std::chrono::steady_clock::now() < end && !(button_event && (gamepad_only || gesture_event))) {
        for (const auto& signal : engine.registry().snapshot()) {
            if (signal.sample.valid && signal.descriptor.level == DataLevel::Events) {
                if (signal.descriptor.path.find("/event/gamepad/") != std::string::npos)
                    button_event = true;
                if (signal.descriptor.path.find("/event/leap/") != std::string::npos)
                    gesture_event = true;
            }
        }
        QCoreApplication::processEvents();
        std::this_thread::sleep_for(5ms);
    }
    std::cout << "GAMEPAD button event=" << button_event << " LEAP legacy gesture=" << gesture_event;
    std::cout << " gamepad_rate=" << gamepad.status().update_hz;
#ifdef INPUTHUB_HAS_LEAP_LEGACY
    if (gesture_event) {
        const auto history = gestures.recent_gestures();
        if (!history.empty()) std::cout << " latest=" << history.back().type << "/" << history.back().state
            << " source_us=" << history.back().service_timestamp_us;
    }
    gestures.stop();
#endif
    std::cout << std::endl;
    gamepad.stop(); engine.stop();
    require(button_event, "Physical gamepad button transition not observed");
#ifdef INPUTHUB_HAS_LEAP_LEGACY
    if (!gamepad_only) require(gesture_event, "Physical Leap legacy gesture not observed");
#endif
    std::cout << (gamepad_only ? "PASS live GameInput buttons"
                              : "PASS live GameInput buttons and legacy Leap gestures") << std::endl;
}
#endif
void temporal_tests() {
    TemporalVideoBuffer buffer(8, 1024);
    const Timestamp base = 1'000'000'000;
    const std::int64_t irregular[]{0, 16, 37, 54, 107, 249, 300};
    for (std::uint64_t i = 0; i < 7; ++i) {
        QImage image(4, 4, QImage::Format_Grayscale8); image.fill(static_cast<int>(i));
        require(buffer.try_push({image, base + irregular[i] * 1'000'000, i}), "video history rejected frame");
    }
    const auto now = base + 300'000'000;
    require(buffer.shifted(now, 0ms)->sequence == 6, "current frame wrong");
    require(buffer.shifted(now, 16ms)->sequence == 6, "16ms lookup assumes frame index");
    require(buffer.shifted(now, 33ms)->sequence == 5, "33ms lookup wrong");
    require(buffer.shifted(now, 50ms)->sequence == 5, "50ms lookup wrong");
    require(buffer.shifted(now, 100ms)->sequence == 5, "100ms lookup wrong");
    require(buffer.shifted(now, 250ms)->sequence == 3, "250ms lookup wrong");
    require(buffer.latest()->timestamp == now && buffer.size() == 7, "video history metadata wrong");
    buffer.clear(); require(!buffer.latest() && buffer.size() == 0, "video history not cleared");
    TemporalVideoBuffer bounded_buffer(2, 1024);
    for (std::uint64_t i = 0; i < 3; ++i) { QImage image(2, 2, QImage::Format_Grayscale8); image.fill(0); bounded_buffer.try_push({image, base + static_cast<Timestamp>(i), i}); }
    require(bounded_buffer.size() == 2 && bounded_buffer.nearest(base)->sequence == 1, "video ring did not evict oldest");
}
void audio_ring_tests() {
    AudioRing ring;
    for (int i = 0; i < 70; ++i) {
        AudioChunk chunk; chunk.length = 2; chunk.bytes[0] = std::byte{0x12}; chunk.bytes[1] = std::byte{0x34};
        require(ring.try_push(chunk), "raw audio chunk rejected");
    }
    const auto batch = ring.since(0);
    require(batch.chunks.size() == 64 && batch.missed == 6 && batch.latest_sequence == 70, "audio ring gap wrong");
    require(ring.dropped() == 0, "Normal history eviction counted as capture loss");
    require(batch.chunks.front().bytes[1] == std::byte{0x34}, "raw audio bytes changed");
    ring.clear(); require(ring.since(70).chunks.empty(), "audio ring not cleared");
}
void osc_network_test() {
    Engine engine;
    SyntheticSource synthetic(engine.registry(), engine.create_channel("parallel"));
    OscSource osc(engine.registry(), engine.create_channel("network"));
    QUdpSocket reservation;
    require(reservation.bind(QHostAddress::LocalHost, 0), "Cannot reserve UDP port");
    const auto port = reservation.localPort(); reservation.close();
    osc.configure({{"port", std::int64_t{port}}, {"bind_address", std::string{"127.0.0.1"}}});
    engine.start(); synthetic.start(); osc.start();
    eventually([&] { return osc.status().connected; });
    QUdpSocket sender;
    const auto payload = osc_message("/custom/foo", ",f", std::bit_cast<std::uint32_t>(0.75f));
    require(sender.writeDatagram(reinterpret_cast<const char*>(payload.data()), static_cast<qint64>(payload.size()),
                                 QHostAddress::LocalHost, port) == static_cast<qint64>(payload.size()), "UDP send failed");
    eventually([&] { return !osc.discovered().empty(); });
    eventually([&] { return engine.registry().snapshot().size() >= 10; });
    const auto learned = osc.discovered();
    require(learned[0].address == "/custom/foo" && learned[0].tags == ",f" && learned[0].messages == 1, "OSC Learn metadata wrong");
    const auto path = learned[0].registered_paths.at(0);
    eventually([&] {
        for (const auto& signal : engine.registry().snapshot()) if (signal.descriptor.path == path)
            return signal.sample.valid && std::get<double>(signal.sample.value) == 0.75;
        return false;
    });
    const auto raw = osc.raw_since(0);
    require(raw.packets.size() == 1 && raw.packets[0].bytes == payload, "Original OSC packet lost");
    const auto synthetic_before = engine.registry().snapshot()[0].updates;
    osc.stop();
    eventually([&] {
        const auto snapshot = engine.registry().snapshot();
        for (const auto& signal : snapshot) if (signal.descriptor.path == path)
            return !signal.sample.valid && snapshot[0].updates > synthetic_before;
        return false;
    });
    osc.reconnect(); eventually([&] { return osc.status().connected; });
    sender.writeDatagram(reinterpret_cast<const char*>(payload.data()), static_cast<qint64>(payload.size()), QHostAddress::LocalHost, port);
    eventually([&] { return osc.discovered()[0].messages == 2; });
    osc.stop(); synthetic.stop(); engine.stop();
}
void osc_failure_test(){
    Engine engine;SyntheticSource peer(engine.registry(),engine.create_channel("peer"));
    OscSource osc(engine.registry(),engine.create_channel("flood"));
    QUdpSocket reservation;require(reservation.bind(QHostAddress::LocalHost,0),"reserve flood port");
    const auto port=reservation.localPort();reservation.close();
    osc.configure({{"port",std::int64_t(port)},{"bind_address",std::string("127.0.0.1")}});
    engine.start();peer.start();osc.start();eventually([&]{return osc.status().connected;});
    QUdpSocket sender;
    auto send=[&](const std::string& address){const auto bytes=osc_message(address,",f",std::bit_cast<std::uint32_t>(.5f));
        sender.writeDatagram(reinterpret_cast<const char*>(bytes.data()),bytes.size(),QHostAddress::LocalHost,port);};
    for(int i=0;i<4600;++i){send("/unknown/"+std::to_string(i));if(i%16==0)std::this_thread::sleep_for(2ms);}
    eventually([&]{return osc.discovered().size()==4096;},5s);
    require(osc.status().dropped>0,"discovery overflow not visible");
    const auto discovered=osc.discovered();const auto path=discovered.front().registered_paths.front();
    const auto old=engine.registry().find(path)->updates;
    for(int i=0;i<20;++i){send(discovered.front().address);std::this_thread::sleep_for(2ms);}
    eventually([&]{return engine.registry().find(path)->updates>old;});
    require(engine.registry().snapshot()[0].updates>10,"OSC flood starved peer");
    std::this_thread::sleep_for(550ms);
    require(engine.registry().find(path)->age_ns>500'000'000,"disappeared OSC sender never became stale");
    osc.stop();osc.configure({{"port",std::int64_t(port)},{"bind_address",std::string("192.0.2.123")}});osc.start();
    eventually([&]{return !osc.status().error.empty();});require(!osc.status().connected&&peer.status().connected,"failed network bind affected peer");
    osc.stop();osc.configure({{"port",std::int64_t(port)},{"bind_address",std::string("127.0.0.1")}});osc.start();
    eventually([&]{return osc.status().connected;});send(discovered.front().address);
    eventually([&]{return engine.registry().find(path)->sample.valid;});
    osc.stop();peer.stop();engine.stop();
}
#ifdef INPUTHUB_HAS_LEAP_ORION
void leap_mapping_test() {
    Engine engine;
    LeapOrionSource leap(engine.registry(), engine.create_channel("mapped"));
    engine.start();
    LEAP_HAND hand{}; hand.id = 7; hand.confidence = 1; hand.palm.position = {{10, 20, 30}};
    hand.palm.velocity = {{1, 2, 3}}; hand.pinch_strength = 0.4f; hand.grab_strength = 0.7f;
    hand.digits[1].finger_id = 99;
    LEAP_TRACKING_EVENT frame{}; frame.info.timestamp = 123456; frame.tracking_frame_id = 55;
    frame.nHands = 1; frame.pHands = &hand;
    leap.ingest(frame, Clock::now(), 3.5);
    eventually([&] { return engine.registry().snapshot()[0].updates > 0; });
    const auto state = engine.registry().snapshot();
    require(state.size() == 32 && std::get<bool>(state[0].sample.value), "HAND A missing");
    require(!std::get<bool>(state[14].sample.value) && state[14].sample.valid, "HAND B absence wrong");
    require(!state[15].sample.valid, "HAND B raw values should be invalid");
    require(std::get<Vec3>(state[2].sample.value).x == 10, "Leap native palm value lost");
    const auto native = leap.latest_native_frame();
    require(native && native->hands[0] && native->hands[0]->digits[1].finger_id == 99,
            "Native finger/joint access lost");
    require(leap.status().latency_ms && *leap.status().latency_ms == 3.5, "Leap latency missing");
    leap.stop(); engine.stop();
}
#endif
void hardware_probe() {
    const auto cameras = VideoSource::enumerate();
    const auto microphones = AudioSource::enumerate();
    const auto midi_inputs = MidiSource::enumerate();
    std::cout << "HARDWARE cameras=" << cameras.size() << " microphones=" << microphones.size()
              << " midi_inputs=" << midi_inputs.size() << '\n';
#ifdef _WIN32
    std::optional<unsigned> input_index, output_index;
    for (const auto& input : midi_inputs) if (input.name.find("Loopback") != std::string::npos) {
        for (UINT output = 0; output < midiOutGetNumDevs(); ++output) {
            MIDIOUTCAPSW caps{};
            if (midiOutGetDevCapsW(output, &caps, sizeof(caps)) != MMSYSERR_NOERROR) continue;
            char utf8[512]{};
            WideCharToMultiByte(CP_UTF8, 0, caps.szPname, -1, utf8, sizeof(utf8), nullptr, nullptr);
            std::cout << "MIDI output " << output << " " << utf8 << '\n';
            if (input.name == utf8) { input_index = input.index; output_index = output; break; }
        }
        if (input_index) break;
    }
    if (input_index) {
        std::cout << "HARDWARE MIDI loopback input " << *input_index << " output " << *output_index << std::endl;
        Engine engine;
        MidiSource midi(engine.registry(), engine.create_channel("loopback"));
        std::unique_ptr<MidiSource> midi_b;
        for (const auto& input : midi_inputs) if (input.name.find("Loopback (B)") != std::string::npos) {
            midi_b = std::make_unique<MidiSource>(engine.registry(), engine.create_channel("loopback_b"));
            midi_b->configure({{"device_index", std::int64_t{input.index}}});
        }
        midi.configure({{"device_index", std::int64_t{*input_index}}});
        engine.start(); midi.start(); if (midi_b) midi_b->start();
        eventually([&] { return midi.status().connected; });
        std::cout << "HARDWARE MIDI input connected" << std::endl;
        HMIDIOUT output{};
        require(midiOutOpen(&output, *output_index, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR,
                "Matching MIDI loopback output unavailable");
        constexpr DWORD cc = 0x00404ab0; // CC 74, value 64, channel 0
        require(midiOutShortMsg(output, cc) == MMSYSERR_NOERROR, "MIDI loopback send failed");
        std::cout << "HARDWARE MIDI CC sent" << std::endl;
        bool received = false;
        try { eventually([&] {
            for (const auto& signal : engine.registry().snapshot())
                if (signal.descriptor.path.ends_with("/cc/74") && signal.sample.valid) return true;
            return false;
        }); received = true; } catch (...) {}
        std::cout << "HARDWARE MIDI observed " << engine.registry().snapshot().size() << " paths; A Hz="
                  << midi.status().update_hz << " B Hz=" << (midi_b ? midi_b->status().update_hz : 0) << '\n';
        midiOutClose(output);
        midi.stop(); if (midi_b) midi_b->stop(); engine.stop();
        require(received, "MIDI loopback CC not delivered to A or B");
        std::cout << "PASS physical WinMM loopback input/output CC\n";
    } else std::cout << "SKIP MIDI loopback pair unavailable\n";
#endif
    if (cameras.empty()) std::cout << "SKIP camera not enumerated by Qt Multimedia\n";
    else {
        Engine engine;
        VideoSource video(engine.registry(), engine.create_channel("hardware_video"));
        SyntheticSource synth(engine.registry(), engine.create_channel("video_peer"));
        SourceConfig camera_settings{{"device_id", cameras.front().id}};
        if (!cameras.front().modes.empty()) {
            const auto& mode = cameras.front().modes.front();
            camera_settings.emplace("width", std::int64_t{mode.width});
            camera_settings.emplace("height", std::int64_t{mode.height});
            camera_settings.emplace("fps", mode.maximum_fps);
        }
        video.configure(camera_settings);
        engine.start(); synth.start(); video.start();
        eventually([&] { return video.status().connected && video.frames().size() >= 2; }, 5s);
        const auto latest = video.frames().latest();
        require(latest && !latest->image.isNull() && latest->timestamp > 0, "Video frame unavailable");
        if (!cameras.front().modes.empty())
            require(latest->image.width() == cameras.front().modes.front().width
                && latest->image.height() == cameras.front().modes.front().height,
                "Selected camera resolution not applied");
        const auto peer_updates = engine.registry().snapshot()[4].updates;
        video.stop();
        eventually([&] { return engine.registry().snapshot()[4].updates > peer_updates; });
        video.reconnect();
        eventually([&] { const auto frame = video.frames().latest(); return video.status().connected && frame && !frame->image.isNull(); }, 5s);
        video.stop(); synth.stop(); engine.stop();
        std::cout << "PASS live camera frames, independent peer and reconnect\n";
    }
    if (microphones.empty()) std::cout << "SKIP microphone not enumerated by Qt Multimedia\n";
    else {
        Engine engine;
        AudioSource audio(engine.registry(), engine.create_channel("hardware_audio"));
        SyntheticSource synth(engine.registry(), engine.create_channel("audio_peer"));
        audio.configure({{"device_id", microphones.front().id},
            {"sample_rate", std::int64_t{microphones.front().preferred_rate}},
            {"channels", std::int64_t{microphones.front().preferred_channels}}});
        engine.start(); synth.start(); audio.start();
        try { eventually([&] { return audio.status().connected && !audio.raw_since(0).chunks.empty(); }, 5s); }
        catch (...) {
            const auto state = audio.status();
            std::cout << "HARDWARE audio diagnostic connected=" << state.connected << " running=" << state.running
                << " error=" << state.error << " raw=" << audio.raw_since(0).chunks.size() << '\n';
            throw;
        }
        const auto raw = audio.raw_since(0);
        require(raw.chunks.back().length > 0 && raw.chunks.back().sample_rate > 0
            && raw.chunks.back().channels > 0 && raw.chunks.back().timestamp > 0, "Raw microphone stream missing");
        const auto peer_updates = engine.registry().snapshot()[11].updates;
        audio.stop();
        eventually([&] { return engine.registry().snapshot()[11].updates > peer_updates; });
        audio.reconnect();
        eventually([&] { return audio.status().connected && !audio.raw_since(raw.latest_sequence).chunks.empty(); }, 5s);
        audio.stop(); synth.stop(); engine.stop();
        std::cout << "PASS live microphone raw stream, independent peer and reconnect\n";
    }
    if (!cameras.empty() && !microphones.empty()) {
        Engine engine;
        SyntheticSource synthetic(engine.registry(), engine.create_channel("concurrent_synth"));
        VideoSource video(engine.registry(), engine.create_channel("concurrent_video"));
        AudioSource audio(engine.registry(), engine.create_channel("concurrent_audio"));
        OscSource osc(engine.registry(), engine.create_channel("concurrent_osc"));
        QUdpSocket reservation;
        require(reservation.bind(QHostAddress::LocalHost, 0), "Cannot reserve concurrent OSC port");
        const auto port = reservation.localPort(); reservation.close();
        video.configure({{"device_id", cameras.front().id}});
        audio.configure({{"device_id", microphones.front().id}});
        osc.configure({{"port", std::int64_t{port}}, {"bind_address", std::string{"127.0.0.1"}}});
        engine.start(); synthetic.start(); video.start(); audio.start(); osc.start();
        eventually([&] { return video.status().connected && audio.status().connected
            && osc.status().connected && synthetic.status().connected; }, 7s);
        QUdpSocket sender;
        const auto payload = osc_message("/concurrent/level", ",f", std::bit_cast<std::uint32_t>(0.5f));
        require(sender.writeDatagram(reinterpret_cast<const char*>(payload.data()), static_cast<qint64>(payload.size()),
            QHostAddress::LocalHost, port) == static_cast<qint64>(payload.size()), "Concurrent OSC send failed");
        eventually([&] { return !osc.discovered().empty(); });
        const auto audio_cursor = audio.raw_since(0).latest_sequence;
        video.stop();
        eventually([&] { return audio.raw_since(audio_cursor).latest_sequence > audio_cursor && synthetic.status().connected; });
        video.reconnect();
        eventually([&] { return video.status().connected && audio.status().connected; }, 5s);
        const auto video_sequence = video.frames().latest()->sequence;
        audio.stop();
        eventually([&] { const auto latest = video.frames().latest();
            return latest && latest->sequence > video_sequence && synthetic.status().connected; });
        audio.reconnect();
        eventually([&] { return audio.status().connected && video.status().connected; }, 5s);
        osc.stop(); audio.stop(); video.stop(); synthetic.stop(); engine.stop();
        std::cout << "PASS concurrent camera, microphone, OSC and synthetic; independent reconnects\n";
    }
}
void hotplug_probe() {
    require(!VideoSource::enumerate().empty(), "Connect a camera before the hot-plug test");
    Engine engine;
    SyntheticSource synthetic(engine.registry(), engine.create_channel("hotplug_peer"));
    VideoSource video(engine.registry(), engine.create_channel("hotplug_video"));
    AudioSource audio(engine.registry(), engine.create_channel("hotplug_audio"));
    engine.start(); synthetic.start(); video.start(); audio.start();
    eventually([&] { return video.status().connected && audio.status().connected; }, 10s);
    const auto before = engine.registry().snapshot()[0].updates;
    std::cout << "READY TO UNPLUG Q2n-4K" << std::endl;
    eventually([&] { return VideoSource::enumerate().empty() && !video.status().connected; }, 60s);
    eventually([&] { return engine.registry().snapshot()[0].updates > before; });
    std::cout << "DISCONNECTED; SYNTHETIC PEER STILL UPDATING; RECONNECT NOW" << std::endl;
    eventually([&] { return !VideoSource::enumerate().empty() && video.status().connected
        && audio.status().connected && video.frames().latest().has_value()
        && !audio.raw_since(0).chunks.empty(); }, 60s);
    video.stop(); audio.stop(); synthetic.stop(); engine.stop();
    std::cout << "PASS physical camera/microphone hot unplug and automatic reconnect" << std::endl;
}
#ifdef INPUTHUB_HAS_LEAP_ORION
void leap_hardware_probe(bool infrared_only = false) {
    Engine engine;
    SyntheticSource synthetic(engine.registry(), engine.create_channel("leap_peer"));
    LeapOrionSource leap(engine.registry(), engine.create_channel("leap_live"));
    const auto configured = qEnvironmentVariable("INPUTHUB_LEAPC_DLL").toStdString();
    leap.configure({{"dll_path", configured.empty() ? std::string(INPUTHUB_LEAPC_BUILD_DLL) : configured},{"infrared",true}});
    engine.start(); synthetic.start(); leap.start();
    eventually([&] { const auto native = leap.latest_native_frame();
        return leap.status().connected && native && native->frame_id > 0; }, 10s);
    const auto initial = leap.latest_native_frame();
    const auto first_status = leap.status();
    std::cout << "LIVE ORION frame=" << initial->frame_id << " rate=" << first_status.update_hz
        << "Hz latency=" << first_status.latency_ms.value_or(-1)
        << (infrared_only ? "ms; unattended infrared probe" : "ms; PLACE A HAND ABOVE CONTROLLER") << std::endl;
    eventually([&] { return leap.latest_native_image() != nullptr; }, 10s);
    const auto infrared = leap.latest_native_image();
    require(infrared && infrared->properties.format == eLeapImageFormat_IR
        && !infrared->infrared[0].empty()
        && infrared->infrared[0].size() == infrared->infrared[1].size()
        && infrared->properties.width > 0 && infrared->properties.height > 0,
        "Leap stereo raw infrared images unavailable");
    std::cout << "LIVE ORION IR " << infrared->properties.width << "x"
              << infrared->properties.height << " left+right frame=" << infrared->frame_id << std::endl;
    if (infrared_only) {
        require(leap.image_history().size() >= 1 && infrared->received > 0,
            "Bounded native infrared history unavailable");
        const auto peer_before=engine.registry().snapshot()[0].updates;
        leap.stop();engine.synchronize();
        eventually([&]{return engine.registry().snapshot()[0].updates>peer_before;});
        require(!leap.status().connected,"Leap software stop remained connected");
        leap.reconnect();
        eventually([&]{const auto image=leap.latest_native_image();return leap.status().connected
            &&image&&image->received>infrared->received;},10s);
        leap.stop(); synthetic.stop(); engine.stop();
        std::cout << "PASS physical Leap stereo raw infrared frames and software reconnect with peer isolation" << std::endl;
        return;
    }
    eventually([&] { const auto native = leap.latest_native_frame();
        return native && (native->hands[0].has_value() || native->hands[1].has_value()); }, 30s);
    const auto hand_frame = leap.latest_native_frame();
    const auto& hand = hand_frame->hands[0] ? hand_frame->hands[0] : hand_frame->hands[1];
    require(hand && hand->id > 0 && std::isfinite(hand->palm.position.x), "Native live hand data invalid");
    bool public_hand = false;
    eventually([&] {
        for (const auto& signal : engine.registry().snapshot())
            if (signal.descriptor.path.ends_with("/presence") && signal.descriptor.path.find("/leap/") != std::string::npos
                && signal.sample.valid && std::get<bool>(signal.sample.value)) public_hand = true;
        return public_hand;
    });
    std::cout << "LIVE HAND tracking_id=" << hand->id << " palm_mm=(" << hand->palm.position.x
        << ',' << hand->palm.position.y << ',' << hand->palm.position.z << ") finger_id="
        << hand->digits[1].finger_id << " frame=" << hand_frame->frame_id << std::endl;
    const auto peer_before = engine.registry().snapshot()[0].updates;
    leap.stop();
    eventually([&] { return engine.registry().snapshot()[0].updates > peer_before; });
    leap.reconnect();
    eventually([&] { const auto native = leap.latest_native_frame();
        return leap.status().connected && native && native->frame_id > hand_frame->frame_id; }, 10s);
    leap.stop(); synthetic.stop(); engine.stop();
    std::cout << "PASS live Orion tracking, native hand data, public signal and adapter reconnect" << std::endl;
}
void leap_hotplug_probe() {
    Engine engine;
    SyntheticSource synthetic(engine.registry(), engine.create_channel("leap_unplug_peer"));
    LeapOrionSource leap(engine.registry(), engine.create_channel("leap_unplug_live"));
    const auto configured = qEnvironmentVariable("INPUTHUB_LEAPC_DLL").toStdString();
    leap.configure({{"dll_path", configured.empty() ? std::string(INPUTHUB_LEAPC_BUILD_DLL) : configured}});
    engine.start(); synthetic.start(); leap.start();
    eventually([&] { const auto native = leap.latest_native_frame();
        return leap.status().connected && native && native->received > 0; }, 10s);
    const auto prior = leap.latest_native_frame()->received;
    const auto peer_before = engine.registry().snapshot()[0].updates;
    std::cout << "READY TO UNPLUG LEAP CONTROLLER" << std::endl;
    eventually([&] { return !leap.status().connected; }, 60s);
    eventually([&] { return engine.registry().snapshot()[0].updates > peer_before; });
    std::cout << "LEAP DISCONNECTED; SYNTHETIC PEER STILL UPDATING; RECONNECT NOW" << std::endl;
    eventually([&] { const auto native = leap.latest_native_frame();
        return leap.status().connected && native && native->received > prior; }, 60s);
    leap.stop(); synthetic.stop(); engine.stop();
    std::cout << "PASS physical Leap hot unplug and automatic tracking reconnect" << std::endl;
}
#endif
void media_file_probe(const QStringList& paths){
    for(const auto& path:paths){Engine engine;SyntheticSource peer(engine.registry(),engine.create_channel("media_peer"));VideoSource video(engine.registry(),engine.create_channel("media"));
        video.configure({{"file_path",path.toStdString()},{"file_loop",true}});engine.start();peer.start();video.start();
        eventually([&]{auto frame=video.frames().latest();return frame&&frame->sequence>=8;},10s);
        const auto first=video.frames().latest();require(first->source_time_ns.has_value(),"media input lost presentation timestamp");
        eventually([&]{auto frame=video.frames().latest();return frame&&frame->sequence>=first->sequence+10;},10s);
        const auto last=video.frames().latest();const double elapsed=double(last->timestamp-first->timestamp)/1e9;
        require(elapsed>0&&video.status().connected&&video.status().dropped==0,"media playback cadence or frame delivery failed");
        const auto updates=engine.registry().snapshot()[0].updates;video.stop();engine.synchronize();eventually([&]{return engine.registry().snapshot()[0].updates>updates;});require(!video.status().connected,"media stop remained connected");
        std::cout<<"PASS MEDIA "<<path.toStdString()<<" fps="<<(last->sequence-first->sequence)/elapsed<<" raw_pts="<<*last->source_time_ns<<" peer isolated\n";peer.stop();engine.stop();
    }
}
void media_transport_probe(const QString& path){
    Engine engine;VideoSource video(engine.registry(),engine.create_channel("media"));
    SyntheticSource peer(engine.registry(),engine.create_channel("media_peer"));
    video.configure({{"file_path",path.toStdString()},{"file_loop",false}});engine.start();peer.start();video.start();
    eventually([&]{return video.playback().duration>3&&video.frames().latest()&&video.frames().latest()->sequence>5;},10s);
    const auto initial=video.playback();require(initial.playing&&!initial.loop,"media transport not linked");
    video.pauseFile();eventually([&]{return video.playback().paused;});std::this_thread::sleep_for(120ms);
    const auto paused=video.frames().latest();std::this_thread::sleep_for(180ms);
    require(paused&&video.frames().latest()->sequence==paused->sequence,"paused video kept producing frames");
    video.seekFile(1.5);eventually([&]{return std::abs(video.playback().position-1.5)<.15;});
    video.setFileSpeed(2);eventually([&]{return std::abs(video.playback().speed-2)<.01;});
    video.playFile();eventually([&]{return !video.playback().paused&&video.playback().position>1.8;});
    require(video.frames().latest()->timestamp>paused->timestamp,"resume lost monotonic time");
    video.setFileSpeed(3);eventually([&]{return std::abs(video.playback().speed-3)<.01;});
    video.stopFile();eventually([&]{return !video.playback().playing&&video.playback().position<.05;});
    require(!video.frames().latest(),"stop left stale acquisition frame");
    video.playFile();eventually([&]{return video.playback().playing&&video.frames().latest();});
    video.seekFile(initial.duration-.35);eventually([&]{return !video.playback().playing;},5s);
    video.setFileLoop(true);video.playFile();eventually([&]{return video.playback().playing&&video.playback().loop;});
    video.seekFile(initial.duration-.25);std::this_thread::sleep_for(550ms);
    require(video.playback().playing&&video.playback().position<2.5,"video loop did not wrap");
    const auto updates=engine.registry().find("/ih/v1/source/synthetic/media_peer/sine")->updates;
    video.stop();eventually([&]{return engine.registry().find("/ih/v1/source/synthetic/media_peer/sine")->updates>updates;});
    require(engine.rejected()==0,"transport generated nonmonotonic/rejected samples");peer.stop();engine.stop();
    std::cout<<"PASS MEDIA TRANSPORT pause resume stop seek 2x 3x end loop monotonic time peer isolation\n";
}
void leap_toggle_probe(QString mock={}){
#ifdef INPUTHUB_HAS_LEAP_ORION
    Engine engine;auto channel=engine.create_channel("toggle_leap");LeapOrionSource leap(engine.registry(),channel);
    leap.configure({{"dll_path",mock.isEmpty()?std::string(INPUTHUB_LEAPC_BUILD_DLL):mock.toStdString()},{"infrared",!mock.isEmpty()}});SyntheticSource peer(engine.registry(),engine.create_channel("toggle_peer"));engine.start();peer.start();leap.start();
    eventually([&]{return leap.status().connected;},10s);double maximum=0;
    if(!mock.isEmpty()){
        QLibrary library(mock);require(library.load(),"mock library load");
        auto requests=reinterpret_cast<unsigned(*)()>(library.resolve("MockImageRequests"));require(requests,"mock image counter missing");
        eventually([&]{return requests()>0;});leap.set_image_demand(false);std::this_thread::sleep_for(40ms);
        const auto before=requests();std::this_thread::sleep_for(120ms);require(requests()==before&&leap.status().connected,"IR demand OFF kept SDK requests or stopped tracking");
        leap.set_image_demand(true);eventually([&]{return requests()>before;});
        std::cout<<"PASS SDK image requests stop/restart with selected demand; tracking remains connected\n";
    }
#ifdef INPUTHUB_HAS_LEAP_LEGACY
    LeapLegacyGestureSource legacy(engine.registry(),std::make_shared<Channel>("legacy_toggle"));legacy.start();
#endif
    for(int i=0;i<40;++i){const auto begin=Clock::now();leap.stop();
#ifdef INPUTHUB_HAS_LEAP_LEGACY
        legacy.stop();
#endif
        maximum=std::max(maximum,double(Clock::now()-begin)/1e6);require(!leap.status().connected,"Leap pause connected");std::this_thread::sleep_for(10ms);leap.start();
#ifdef INPUTHUB_HAS_LEAP_LEGACY
        legacy.start();
#endif
        QCoreApplication::processEvents();std::this_thread::sleep_for(15ms);}
    require(maximum<50,"Leap stop blocked UI");leap.stop();peer.stop();engine.stop();std::cout<<"PASS LEAP 40 software toggles max_stop_ms="<<maximum<<"\n";
#endif
}
int main(int argc, char* argv[]) {
    qputenv("QT_MEDIA_BACKEND","windows");
    QGuiApplication app(argc, argv);
    if(app.arguments().contains("--video-transport")){try{media_transport_probe(app.arguments().value(app.arguments().indexOf("--video-transport")+1));return 0;}catch(const std::exception& e){std::cerr<<"FAIL TRANSPORT "<<e.what()<<'\n';return 1;}}
    if(app.arguments().contains("--video-files")){try{media_file_probe(app.arguments().mid(app.arguments().indexOf("--video-files")+1));return 0;}catch(const std::exception& e){std::cerr<<"FAIL MEDIA "<<e.what()<<'\n';return 1;}}
    if(app.arguments().contains("--leap-toggle")){try{const auto index=app.arguments().indexOf("--mock-leap");leap_toggle_probe(index>=0?app.arguments().value(index+1):QString{});return 0;}catch(const std::exception& e){std::cerr<<"FAIL LEAP "<<e.what()<<'\n';return 1;}}
#ifdef _WIN32
    if (app.arguments().contains("--midi-all")) {
        try { midi_all_ports_probe(); return 0; }
        catch (const std::exception& error) { std::cerr << "FAIL MIDI all: " << error.what() << '\n'; return 1; }
    }
    if (app.arguments().contains("--live-controllers")) {
        try { live_controllers_probe(); return 0; }
        catch (const std::exception& error) { std::cerr << "FAIL live controllers: " << error.what() << '\n'; return 1; }
    }
    if (app.arguments().contains("--gamepad-live")) {
        try { live_controllers_probe(true); return 0; }
        catch (const std::exception& error) { std::cerr << "FAIL live gamepad: " << error.what() << '\n'; return 1; }
    }
#endif
    if (app.arguments().contains("--hotplug")) {
        try { hotplug_probe(); return 0; }
        catch (const std::exception& error) { std::cerr << "FAIL hot-plug: " << error.what() << '\n'; return 1; }
    }
#ifdef INPUTHUB_HAS_LEAP_ORION
    if (app.arguments().contains("--leap-hardware")) {
        try { leap_hardware_probe(); return 0; }
        catch (const std::exception& error) { std::cerr << "FAIL live Leap: " << error.what() << '\n'; return 1; }
    }
    if (app.arguments().contains("--leap-ir")) {
        try { leap_hardware_probe(true); return 0; }
        catch (const std::exception& error) { std::cerr << "FAIL Leap infrared: " << error.what() << '\n'; return 1; }
    }
    if (app.arguments().contains("--leap-hotplug")) {
        try { leap_hotplug_probe(); return 0; }
        catch (const std::exception& error) { std::cerr << "FAIL Leap hot-plug: " << error.what() << '\n'; return 1; }
    }
#endif
    const std::pair<const char*, void(*)()> cases[]{
        {"OSC messages bundles and malformed packets", parser_tests},
        {"MIDI raw meanings and all required message types", midi_tests},
        {"timestamp-based video buffer including 50 ms", temporal_tests},
        {"bounded raw audio access and gaps", audio_ring_tests},
        {"OSC UDP Learn, source isolation and reconnect", osc_network_test},
        {"OSC flood limit, sender disappearance and bind recovery", osc_failure_test},
#ifdef INPUTHUB_HAS_LEAP_ORION
        {"Orion indexed hands and native frame access", leap_mapping_test},
#endif
    };
    int failures = 0;
    for (const auto& [name, test] : cases) {
        try { test(); std::cout << "PASS " << name << '\n'; }
        catch (const std::exception& error) { ++failures; std::cerr << "FAIL " << name << ": " << error.what() << '\n'; }
    }
    if (app.arguments().contains("--hardware")) {
        try { hardware_probe(); }
        catch (const std::exception& error) { ++failures; std::cerr << "FAIL hardware probe: " << error.what() << '\n'; }
    }
    return failures ? 1 : 0;
}
