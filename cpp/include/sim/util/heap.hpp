#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <random>
#include <vector>

namespace sim::util {

class SeededRng {
public:
    explicit SeededRng(std::uint64_t seed);

    std::uint64_t next_u64();
    double next_double(); // [0, 1)
    std::uint32_t next_u32(std::uint32_t min, std::uint32_t max);
    bool next_bool(double probability = 0.5);

    std::mt19937_64& engine() { return engine_; }

private:
    std::mt19937_64 engine_;
    std::uniform_real_distribution<double> unit_dist_{0.0, 1.0};
};

template <typename T>
class MinHeap {
public:
    void push(T value) {
        heap_.push_back(std::move(value));
        std::push_heap(heap_.begin(), heap_.end(), cmp_);
    }

    T pop() {
        std::pop_heap(heap_.begin(), heap_.end(), cmp_);
        T top = std::move(heap_.back());
        heap_.pop_back();
        return top;
    }

    const T& top() const { return heap_.front(); }
    bool empty() const { return heap_.empty(); }
    std::size_t size() const { return heap_.size(); }

private:
    std::vector<T> heap_;
    std::function<bool(const T&, const T&)> cmp_ = std::greater<T>{};
};

} // namespace sim::util
