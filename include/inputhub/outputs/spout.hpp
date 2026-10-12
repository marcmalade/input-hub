#pragma once
#include "inputhub/analysis/perception.hpp"
#include <atomic>
#include <mutex>

namespace inputhub::outputs {
struct MediaStatus { std::string stream,sender,error;bool connected{};double hz{};
    std::uint64_t frames{},failures{};Timestamp last_time{}; };
// Media output is intentionally separate from DATA routing; each sender owns
// its own worker and DirectX context. A future Syphon adapter can use this shape.
class SpoutOutput final {
public:
    SpoutOutput(const VideoSource& video,const Perception& perception);
    ~SpoutOutput();
    void start();
    void stop();
    std::vector<MediaStatus> statuses()const;
private:
    struct Sender;
    const VideoSource& video_;const Perception& perception_;
    std::vector<std::unique_ptr<Sender>> senders_;
};
}
