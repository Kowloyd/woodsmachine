#pragma once
#include <array>
#include <atomic>
#include <memory>
namespace wwx
{
/// Wait-free single-producer / single-consumer hand-over of a trivially copyable object (triple buffer).
/// The GUI thread publishes whole states; the audio thread always sees a complete one and never blocks.
template <typename T> class RtExchange
{
public:
    RtExchange() : slots (std::make_unique<std::array<T, 3>>()) {}
    void publish (const T& v) noexcept { (*slots)[size_t (back)] = v; back = middle.exchange (back | kFresh, std::memory_order_acq_rel) & 3; }
    /// Audio thread. Returns true when a new state was picked up.
    bool refresh() noexcept
    {
        if ((middle.load (std::memory_order_relaxed) & kFresh) == 0) return false;
        front = middle.exchange (front, std::memory_order_acq_rel) & 3; return true;
    }
    const T& read() const noexcept { return (*slots)[size_t (front)]; }
private:
    static constexpr int kFresh = 4;
    std::unique_ptr<std::array<T, 3>> slots;
    std::atomic<int> middle { 1 }; int back = 0, front = 2;
};
}
