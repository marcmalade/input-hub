#include "inputhub/sources/audio_source.hpp"
#include <QAudioDevice>
#include <QAudioSource>
#include <QMediaDevices>
#include <QThread>
#include <QTimer>
#include <cstring>
#include <stdexcept>

namespace inputhub {
AudioRing::AudioRing() : slots_(64) {}
bool AudioRing::try_push(AudioChunk chunk) {
    std::unique_lock lock(mutex_, std::try_to_lock);
    if (!lock.owns_lock()) { ++dropped_; return false; }
    chunk.sequence = ++sequence_;
    if (size_ == slots_.size()) {
        head_ = (head_ + 1) % slots_.size();
        --size_;
    }
    slots_[(head_ + size_) % slots_.size()] = std::move(chunk);
    ++size_;
    return true;
}
AudioBatch AudioRing::since(std::uint64_t cursor) const {
    std::lock_guard lock(mutex_);
    AudioBatch result; result.latest_sequence = sequence_;
    if (size_ && cursor < slots_[head_].sequence - 1)
        result.missed = slots_[head_].sequence - 1 - cursor;
    for (std::size_t i = 0; i < size_; ++i) {
        const auto& chunk = slots_[(head_ + i) % slots_.size()];
        if (chunk.sequence > cursor) result.chunks.push_back(chunk);
    }
    return result;
}
void AudioRing::clear() { std::lock_guard lock(mutex_); size_ = 0; head_ = 0; }
namespace {
double amplitude(const std::byte* pointer, QAudioFormat::SampleFormat format) {
    switch (format) {
    case QAudioFormat::UInt8: return std::abs(static_cast<int>(std::to_integer<std::uint8_t>(*pointer)) - 128) / 128.0;
    case QAudioFormat::Int16: {
        std::int16_t value{}; std::memcpy(&value, pointer, 2);
        return std::abs(static_cast<double>(value) / 32768.0);
    }
    case QAudioFormat::Int32: {
        std::int32_t value{}; std::memcpy(&value, pointer, 4);
        return std::abs(static_cast<double>(value) / 2147483648.0);
    }
    case QAudioFormat::Float: {
        float value{}; std::memcpy(&value, pointer, 4);
        return std::isfinite(value) ? std::clamp(std::abs(static_cast<double>(value)), 0.0, 1.0) : 0;
    }
    default: return 0;
    }
}
class AudioWorker final : public QObject {
public:
    AudioWorker(SourceMetrics& metrics, AudioRing& ring, const std::array<SignalId, 9>& levels,
                SignalId rate_id, SignalId channel_id)
        : metrics_(metrics), ring_(ring), levels_(levels), rate_id_(rate_id), channel_id_(channel_id) {}
    void open(AudioSource::Settings settings) {
        enabled_ = true; settings_ = std::move(settings);
        if (!devices_) {
            devices_ = std::make_unique<QMediaDevices>();
            QObject::connect(devices_.get(), &QMediaDevices::audioInputsChanged, this, [this] { if (enabled_) retry(); });
        }
        if (!retry_timer_) {
            retry_timer_ = std::make_unique<QTimer>(); retry_timer_->setInterval(1000);
            QObject::connect(retry_timer_.get(), &QTimer::timeout, this, [this] { retry(); });
        }
        retry_timer_->start(); retry();
    }
    void close() {
        enabled_ = false;
        if (retry_timer_) retry_timer_->stop();
        tear_down(); ring_.clear(); metrics_.connected(false);
    }
private:
    void tear_down() {
        if (audio_) audio_->stop();
        input_ = nullptr; audio_.reset();
        carry_length_ = 0;
    }
    void retry() {
        if (!enabled_) return;
        QAudioDevice selected;
        if (settings_.device_id.empty()) selected = QMediaDevices::defaultAudioInput();
        else for (const auto& device : QMediaDevices::audioInputs())
            if (device.id().toHex().toStdString() == settings_.device_id) selected = device;
        if (selected.isNull()) { tear_down(); metrics_.connected(false); metrics_.error("Microphone unavailable"); return; }
        if (audio_ && selected == device_ && audio_->state() != QtAudio::StoppedState
            && Clock::now() - last_audio_ < 2'000'000'000) return;
        tear_down(); metrics_.connected(false);
        auto format = selected.preferredFormat();
        if (settings_.sample_rate) format.setSampleRate(settings_.sample_rate);
        if (settings_.channels) format.setChannelCount(settings_.channels);
        if (!selected.isFormatSupported(format)) {
            metrics_.error("Requested audio format unavailable"); return;
        }
        device_ = selected; format_ = format;
        audio_ = std::make_unique<QAudioSource>(selected, format);
        audio_->setBufferSize(32768);
        input_ = audio_->start();
        if (!input_) {
            metrics_.error("Audio input failed to start (Qt error " + std::to_string(static_cast<int>(audio_->error()))
                + ", state " + std::to_string(static_cast<int>(audio_->state())) + ")");
            tear_down(); return;
        }
        QObject::connect(input_, &QIODevice::readyRead, this, [this] { read_ready(); });
        QObject::connect(audio_.get(), &QAudioSource::stateChanged, this, [this](QtAudio::State state) {
            if (state == QtAudio::StoppedState && enabled_) {
                metrics_.connected(false); metrics_.error("Audio device stopped");
            }
        });
        last_audio_ = Clock::now(); metrics_.clear_error();
    }
    void read_ready() {
        if (!enabled_ || !input_) return;
        const int channels = format_.channelCount();
        const int bytes_per_sample = format_.bytesPerSample();
        const int frame_bytes = channels * bytes_per_sample;
        if (frame_bytes <= 0) return;
        const auto receipt=Clock::now();
        const auto pending=input_->bytesAvailable()+static_cast<qint64>(carry_length_);
        auto sample_time=std::max<Timestamp>(0,receipt-static_cast<Timestamp>(
            (pending/frame_bytes)*1e9/format_.sampleRate()));
        while (input_->bytesAvailable() > 0) {
            AudioChunk chunk;
            if (carry_length_) std::memcpy(chunk.bytes.data(), carry_.data(), carry_length_);
            const auto wanted = static_cast<qint64>(chunk.bytes.size() - carry_length_);
            const auto length = input_->read(reinterpret_cast<char*>(chunk.bytes.data() + carry_length_), wanted);
            if (length <= 0) break;
            const auto received = carry_length_ + static_cast<std::size_t>(length);
            chunk.length = received / frame_bytes * frame_bytes;
            carry_length_ = received - chunk.length;
            if (carry_length_) std::memcpy(carry_.data(), chunk.bytes.data() + chunk.length, carry_length_);
            if (!chunk.length) continue;
            chunk.timestamp = Clock::now();
            chunk.first_sample=sample_time;
            sample_time+=static_cast<Timestamp>((chunk.length/frame_bytes)*1e9/format_.sampleRate());
            chunk.sample_rate = format_.sampleRate(); chunk.channels = channels; chunk.format = format_.sampleFormat();
            std::array<double, 9> peak{};
            for (std::size_t offset = 0; offset + frame_bytes <= chunk.length; offset += frame_bytes)
                for (int channel = 0; channel < channels; ++channel) {
                    const auto level = amplitude(chunk.bytes.data() + offset + channel * bytes_per_sample, format_.sampleFormat());
                    peak[0] = std::max(peak[0], level);
                    if (channel < 8) peak[static_cast<std::size_t>(channel + 1)] = std::max(peak[static_cast<std::size_t>(channel + 1)], level);
                }
            const auto before = ring_.dropped();
            ring_.try_push(std::move(chunk));
            metrics_.drop(ring_.dropped() - before);
            const auto time = Clock::now(); last_audio_ = time;
            metrics_.connected(true); metrics_.clear_error(); metrics_.tick(time);
            const auto queue = metrics_.channel();
            queue->publish(levels_[0], {peak[0], {}, time, true, 1});
            for (int channel = 0; channel < std::min(channels, 8); ++channel)
                queue->publish(levels_[static_cast<std::size_t>(channel + 1)], {peak[static_cast<std::size_t>(channel + 1)], {}, time, true, 1});
            queue->publish(rate_id_, {std::int64_t{format_.sampleRate()}, {}, time, true, 1});
            queue->publish(channel_id_, {std::int64_t{channels}, {}, time, true, 1});
        }
    }
    SourceMetrics& metrics_;
    AudioRing& ring_;
    const std::array<SignalId, 9>& levels_;
    SignalId rate_id_{}, channel_id_{};
    AudioSource::Settings settings_;
    QAudioDevice device_;
    QAudioFormat format_;
    std::unique_ptr<QMediaDevices> devices_;
    std::unique_ptr<QTimer> retry_timer_;
    std::unique_ptr<QAudioSource> audio_;
    QIODevice* input_{};
    bool enabled_{};
    Timestamp last_audio_{};
    std::array<std::byte, 8192> carry_{};
    std::size_t carry_length_{};
};
}
struct AudioSource::Impl { QThread thread; AudioWorker* worker{}; };
AudioSource::AudioSource(Registry& registry, std::shared_ptr<Channel> channel)
    : impl_(std::make_unique<Impl>()), metrics_(channel->source_id, "audio", channel) {
    const auto id = metrics_.status().id;
    const auto root = "/ih/v1/source/audio/" + id + "/";
    levels_[0] = registry.register_signal({root + "level", "Input peak level", id,
        SignalType::Continuous, DataLevel::Normalized, "unitless", {}, Range{0, 1}, {}});
    for (int i = 0; i < 8; ++i)
        levels_[static_cast<std::size_t>(i + 1)] = registry.register_signal({root + "channel/" + std::to_string(i) + "/level",
            "Input channel peak", id, SignalType::Continuous, DataLevel::Normalized, "unitless", {}, Range{0, 1}, {}});
    sample_rate_id_ = registry.register_signal({root + "sample_rate", "Audio sample rate", id, SignalType::Integer, DataLevel::Raw, "Hz", {}, {}, {}});
    channel_count_id_ = registry.register_signal({root + "channels", "Audio channels", id, SignalType::Integer, DataLevel::Raw, "count", {}, {}, {}});
    impl_->worker = new AudioWorker(metrics_, ring_, levels_, sample_rate_id_, channel_count_id_);
    impl_->worker->moveToThread(&impl_->thread); impl_->thread.start();
}
AudioSource::~AudioSource() {
    stop();
    QMetaObject::invokeMethod(impl_->worker, [worker = impl_->worker] { delete worker; }, Qt::BlockingQueuedConnection);
    impl_->thread.quit(); impl_->thread.wait();
}
std::vector<AudioDeviceInfo> AudioSource::enumerate() {
    std::vector<AudioDeviceInfo> result;
    for (const auto& device : QMediaDevices::audioInputs()) {
        const auto format = device.preferredFormat();
        result.push_back({device.id().toHex().toStdString(), device.description().toStdString(),
                          format.sampleRate(), format.channelCount(), device.isDefault()});
    }
    return result;
}
void AudioSource::configure(SourceConfig config) {
    Settings next;
    for (const auto& [key, value] : config) {
        if (key == "device_id" && std::holds_alternative<std::string>(value)) next.device_id = std::get<std::string>(value);
        else if (key == "sample_rate" && std::holds_alternative<std::int64_t>(value)) {
            const auto requested = std::get<std::int64_t>(value);
            if (requested < 0 || requested > 384000) throw std::invalid_argument("Invalid audio sample rate");
            next.sample_rate = static_cast<int>(requested);
        }
        else if (key == "channels" && std::holds_alternative<std::int64_t>(value)) {
            const auto requested = std::get<std::int64_t>(value);
            if (requested < 0 || requested > 64) throw std::invalid_argument("Invalid audio channel count");
            next.channels = static_cast<int>(requested);
        }
        else throw std::invalid_argument("Unknown audio option or wrong type: " + key);
    }
    std::lock_guard lock(lifecycle_);
    if (started_) throw std::logic_error("Stop audio before configuring");
    settings_ = std::move(next);
}
void AudioSource::start() {
    std::lock_guard lock(lifecycle_);
    if (started_) return;
    started_ = true;
    QMetaObject::invokeMethod(impl_->worker, [worker = impl_->worker, settings = settings_] { worker->open(settings); }, Qt::QueuedConnection);
}
void AudioSource::stop() {
    std::lock_guard lock(lifecycle_);
    if (!started_) return;
    started_ = false;
    QMetaObject::invokeMethod(impl_->worker, [worker = impl_->worker] { worker->close(); }, Qt::BlockingQueuedConnection);
}
void AudioSource::reconnect() { stop(); start(); }
SourceStatus AudioSource::status() const {
    auto result = metrics_.status();
    std::lock_guard lock(lifecycle_); result.running = started_;
    return result;
}
SourceConfig AudioSource::configuration() const {
    std::lock_guard lock(lifecycle_);
    return {{"device_id",settings_.device_id},{"sample_rate",std::int64_t(settings_.sample_rate)},
        {"channels",std::int64_t(settings_.channels)}};
}
}
