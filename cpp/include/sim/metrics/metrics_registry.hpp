#pragma once

#include "sim/types.hpp"

#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace sim::metrics {

enum class MetricType { Counter, Gauge, Histogram };

struct LabelSet {
    std::map<std::string, std::string> labels;

    bool operator<(const LabelSet& other) const { return labels < other.labels; }
};

struct HistogramBucket {
    double le{0.0};
    std::uint64_t count{0};
};

class Counter {
public:
    void inc(double value = 1.0);
    double value() const;

private:
    std::atomic<double> value_{0.0};
};

class Gauge {
public:
    void set(double value);
    void inc(double value = 1.0);
    void dec(double value = 1.0);
    double value() const;

private:
    std::atomic<double> value_{0.0};
};

class Histogram {
public:
    explicit Histogram(std::vector<double> buckets);

    void observe(double value);
    double sum() const;
    std::uint64_t count() const;
    std::vector<HistogramBucket> buckets() const;

private:
    std::vector<double> bucket_bounds_;
    mutable std::mutex mutex_;
    std::vector<std::uint64_t> bucket_counts_;
    double sum_{0.0};
    std::uint64_t count_{0};
};

struct MetricFamily {
    std::string name;
    std::string help;
    MetricType type;
    std::map<LabelSet, Counter> counters;
    std::map<LabelSet, Gauge> gauges;
    std::map<LabelSet, std::unique_ptr<Histogram>> histograms;
};

class MetricsRegistry {
public:
    MetricsRegistry();

    Counter& counter(const std::string& name, const LabelSet& labels = {});
    Gauge& gauge(const std::string& name, const LabelSet& labels = {});
    Histogram& histogram(const std::string& name, const LabelSet& labels = {},
                         std::vector<double> buckets = {0.001, 0.005, 0.01, 0.05, 0.1, 0.5, 1.0});

    std::string export_prometheus() const;
    void export_csv(const std::string& path) const;

    // Convenience metrics
    void record_tick_duration(double seconds);
    void record_routing_time(double seconds);
    void record_packet_flow(bool success);
    void record_queue_depth(double depth);
    void set_node_health(NodeId node, bool healthy);
    void set_link_health(EdgeId edge, bool healthy);
    void reset();

private:
    mutable std::mutex mutex_;
    std::unordered_map<std::string, MetricFamily> families_;

    MetricFamily& get_or_create(const std::string& name, MetricType type,
                                const std::string& help = "");
    void init_defaults();
};

} // namespace sim::metrics
