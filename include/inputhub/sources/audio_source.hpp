#pragma once
#include "inputhub/sources/detail/metrics.hpp"
#include <QAudioFormat>
#include <array>
#include <deque>

namespace inputhub {
struct AudioDeviceInfo { std::string id, description; int preferred_rate{}, preferred_channels{}; bool is_default{}; };
struct AudioChunk {
    std::array<std::byte, 8192> bytes{};
    std::size_t length{};
    std::uint64_t sequence{};
    Timestamp timestamp{};
    Timestamp first_sample{}; // estimated sample clock; receipt timestamp stays untouched
    int sample_rate{}, channels{};
    QAudioFormat::SampleFormat format{QAudioFormat::Unknown};
};
struct AudioBatch { std::vector<AudioChunk> chunks; std::uint64_t latest_sequence{}, missed{}; };
class AudioRing {
public:
    AudioRing();
    bool try_push(AudioChunk chunk);
    AudioBatch since(std::uint64_t cursor) const;
    void clear();
    std::uint64_t dropped() const noexcept { return dropped_.load(); }
private:
    mutable std::mutex mutex_;
    std::vector<AudioChunk> slots_;
    std::size_t head_{}, size_{};
    std::uint64_t sequence_{};
    std::atomic<std::uint64_t> dropped_{0};
};
class AudioSource final : public Source {
public:
    AudioSource(Registry& registry, std::shared_ptr<Channel> channel);
    ~AudioSource() override;
    static std::vector<AudioDeviceInfo> enumerate();
    void configure(SourceConfig config) override;
    void start() override;
    void stop() override;
    void reconnect() override;
    SourceStatus status() const override;
    SourceConfig configuration() const override;
    AudioBatch raw_since(std::uint64_t cursor) const { return ring_.since(cursor); }
    struct Settings { std::string device_id; int sample_rate{}, channels{}; };
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    SourceMetrics metrics_;
    AudioRing ring_;
    std::array<SignalId, 9> levels_{};
    SignalId sample_rate_id_{}, channel_count_id_{};
    Settings settings_;
    mutable std::mutex lifecycle_;
    bool started_{};
};
}
