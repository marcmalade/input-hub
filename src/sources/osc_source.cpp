#include "inputhub/sources/osc_source.hpp"
#include <QHostAddress>
#include <QNetworkDatagram>
#include <QThread>
#include <QTimer>
#include <QUdpSocket>
#include <algorithm>
#include <deque>
#include <stdexcept>

namespace inputhub {
namespace {
class OscWorker final : public QObject {
public:
    OscWorker(Registry& registry, SourceMetrics& metrics, std::mutex& learn_mutex,
              std::unordered_map<std::string, OscLearnEntry>& learned,
              std::mutex& raw_mutex, std::deque<OscRawPacket>& raw, std::uint64_t& raw_sequence)
        : registry_(registry), metrics_(metrics), learn_mutex_(learn_mutex), learned_(learned),
          raw_mutex_(raw_mutex), raw_(raw), raw_sequence_(raw_sequence) {}
    void open(std::uint16_t port, std::string address) {
        enabled_ = true; port_ = port; address_ = std::move(address);
        if (!retry_timer_) {
            retry_timer_ = std::make_unique<QTimer>(); retry_timer_->setInterval(1000);
            QObject::connect(retry_timer_.get(), &QTimer::timeout, this, [this] { retry(); });
        }
        retry_timer_->start(); retry();
    }
    void close() {
        enabled_ = false;
        if (retry_timer_) retry_timer_->stop();
        socket_.reset(); metrics_.connected(false);
    }
private:
    void retry() {
        if (!enabled_ || (socket_ && socket_->state() == QAbstractSocket::BoundState)) return;
        socket_ = std::make_unique<QUdpSocket>();
        QHostAddress host;
        if (!host.setAddress(QString::fromStdString(address_))) {
            metrics_.error("Invalid OSC bind address"); return;
        }
        if (!socket_->bind(host, port_, QAbstractSocket::DontShareAddress)) {
            metrics_.connected(false); metrics_.error(socket_->errorString().toStdString()); socket_.reset(); return;
        }
        QObject::connect(socket_.get(), &QUdpSocket::readyRead, this, [this] { receive(); });
        metrics_.connected(true); metrics_.clear_error();
    }
    void receive() {
        unsigned budget = 256;
        while (enabled_ && socket_ && socket_->hasPendingDatagrams() && budget--) {
            const auto datagram = socket_->receiveDatagram(65507);
            const auto time = Clock::now();
            const auto payload = datagram.data();
            if (payload.isEmpty() || payload.size() > 65507) { metrics_.drop(); continue; }
            std::vector<OscMessage> messages;
            std::string error;
            const auto view = std::span(reinterpret_cast<const std::byte*>(payload.constData()),
                                        static_cast<std::size_t>(payload.size()));
            if (!parse_osc(view, time, messages, error)) { metrics_.drop(); metrics_.error(error); continue; }
            {
                std::unique_lock lock(raw_mutex_, std::try_to_lock);
                if (lock.owns_lock()) {
                    if (raw_.size() == 64) raw_.pop_front();
                    raw_.push_back({std::vector<std::byte>(view.begin(), view.end()), time, ++raw_sequence_});
                } else metrics_.drop();
            }
            for (const auto& message : messages) {
                try { handle(message); } catch (...) { metrics_.drop(); metrics_.error("OSC registration failed"); }
            }
            metrics_.tick(time);
        }
        if (enabled_ && socket_ && socket_->hasPendingDatagrams())
            QTimer::singleShot(0, this, [this] { receive(); });
    }
    void handle(const OscMessage& message) {
        std::vector<std::string> paths;
        const auto count = std::max<std::size_t>(message.arguments.size(), 1);
        for (std::size_t index = 0; index < count; ++index) {
            const auto type = message.arguments.empty() ? 'I' : message.arguments[index].tag;
            const auto key = message.address + "#" + std::to_string(index) + "#" + type;
            auto found = handles_.find(key);
            if (found == handles_.end()) {
                if(handles_.size()>=4096){metrics_.drop();metrics_.error("OSC discovery limit reached (4096 signals)");continue;}
                const bool event = type == 'I';
                const auto family = event ? "/ih/v1/event/osc/" : "/ih/v1/source/osc/";
                const auto path = std::string(family) + metrics_.id() + "/" + osc_path_suffix(message.address)
                    + "/arg/" + std::to_string(index) + "/tag/" + std::to_string(static_cast<unsigned char>(type));
                SignalType signal_type = SignalType::Continuous;
                if (event) signal_type = SignalType::Event;
                else if (type == 'T' || type == 'F') signal_type = SignalType::Boolean;
                else if (type == 'i' || type == 'h') signal_type = SignalType::Integer;
                else if (type == 's' || type == 'S' || type == 'b') signal_type = SignalType::Text;
                const auto id = registry_.register_signal({path, message.address, metrics_.id(),
                    signal_type, event ? DataLevel::Events : DataLevel::Raw, "OSC",
                    {}, {}, {{"osc_address", message.address}, {"osc_tag", std::string(1, type)}}});
                found = handles_.emplace(key, id).first;
                path_by_key_[key] = path;
            }
            paths.push_back(path_by_key_.at(key));
            const auto value = message.arguments.empty() ? Value{std::int64_t{1}} : message.arguments[index].value;
            metrics_.channel()->publish(found->second, {value, value, message.received, true, 1});
        }
        const auto tags = [&] {
            std::string result{","};
            for (const auto& arg : message.arguments) result += arg.tag;
            return result;
        }();
        if(paths.empty())return;
        {
            std::lock_guard lock(learn_mutex_);
            auto& entry = learned_[message.address];
            entry.address = message.address; entry.tags = tags;
            entry.last_seen = message.received; ++entry.messages;
            for (auto& path : paths)
                if (std::find(entry.registered_paths.begin(), entry.registered_paths.end(), path) == entry.registered_paths.end())
                    entry.registered_paths.push_back(std::move(path));
        }
    }
    Registry& registry_;
    SourceMetrics& metrics_;
    std::mutex& learn_mutex_, &raw_mutex_;
    std::unordered_map<std::string, OscLearnEntry>& learned_;
    std::deque<OscRawPacket>& raw_;
    std::uint64_t& raw_sequence_;
    std::unordered_map<std::string, SignalId> handles_;
    std::unordered_map<std::string, std::string> path_by_key_;
    std::unique_ptr<QTimer> retry_timer_;
    std::unique_ptr<QUdpSocket> socket_;
    bool enabled_{};
    std::uint16_t port_{};
    std::string address_;
};
}
struct OscSource::Impl { QThread thread; OscWorker* worker{}; };
OscSource::OscSource(Registry& registry, std::shared_ptr<Channel> channel)
    : impl_(std::make_unique<Impl>()), registry_(registry), metrics_(channel->source_id, "osc", channel) {
    impl_->worker = new OscWorker(registry_, metrics_, learn_mutex_, learned_, raw_mutex_, raw_packets_, raw_sequence_);
    impl_->worker->moveToThread(&impl_->thread); impl_->thread.start();
}
OscSource::~OscSource() {
    stop();
    QMetaObject::invokeMethod(impl_->worker, [worker = impl_->worker] { delete worker; }, Qt::BlockingQueuedConnection);
    impl_->thread.quit(); impl_->thread.wait();
}
void OscSource::configure(SourceConfig config) {
    std::uint16_t port = 9000; std::string address = "0.0.0.0";
    for (const auto& [key, value] : config) {
        if (key == "port" && std::holds_alternative<std::int64_t>(value)) {
            const auto candidate = std::get<std::int64_t>(value);
            if (candidate < 1 || candidate > 65535) throw std::invalid_argument("OSC port outside 1..65535");
            port = static_cast<std::uint16_t>(candidate);
        } else if (key == "bind_address" && std::holds_alternative<std::string>(value)) address = std::get<std::string>(value);
        else throw std::invalid_argument("Unknown OSC option or wrong type: " + key);
    }
    std::lock_guard lock(lifecycle_);
    if (started_) throw std::logic_error("Stop OSC before configuring");
    port_ = port; bind_address_ = std::move(address);
}
SourceConfig OscSource::configuration() const {
    std::lock_guard lock(lifecycle_);
    return {{"port",std::int64_t(port_)},{"bind_address",bind_address_}};
}
void OscSource::start() {
    std::lock_guard lock(lifecycle_);
    if (started_) return;
    started_ = true;
    QMetaObject::invokeMethod(impl_->worker, [worker = impl_->worker, port = port_, address = bind_address_] {
        worker->open(port, address);
    }, Qt::QueuedConnection);
}
void OscSource::stop() {
    std::lock_guard lock(lifecycle_);
    if (!started_) return;
    started_ = false;
    QMetaObject::invokeMethod(impl_->worker, [worker = impl_->worker] { worker->close(); }, Qt::BlockingQueuedConnection);
}
void OscSource::reconnect() { stop(); start(); }
SourceStatus OscSource::status() const {
    auto result = metrics_.status();
    std::lock_guard lock(lifecycle_); result.running = started_;
    return result;
}
std::vector<OscLearnEntry> OscSource::discovered() const {
    std::lock_guard lock(learn_mutex_);
    std::vector<OscLearnEntry> result; result.reserve(learned_.size());
    for (const auto& [_, entry] : learned_) result.push_back(entry);
    return result;
}
OscRawBatch OscSource::raw_since(std::uint64_t cursor) const {
    std::lock_guard lock(raw_mutex_);
    OscRawBatch result; result.latest_sequence = raw_sequence_;
    if (!raw_packets_.empty() && cursor < raw_packets_.front().sequence - 1)
        result.missed = raw_packets_.front().sequence - 1 - cursor;
    for (const auto& packet : raw_packets_) if (packet.sequence > cursor) result.packets.push_back(packet);
    return result;
}
}
