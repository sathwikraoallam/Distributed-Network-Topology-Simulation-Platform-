#include "sim/metrics/metrics_registry.hpp"
#include "sim/types.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <sstream>

namespace sim::metrics {

// Counter
void Counter::inc(double value) {
    double expected = value_.load();
    while (!value_.compare_exchange_weak(expected, expected + value)) {}
}

double Counter::value() const { return value_.load(); }

// Gauge
void Gauge::set(double value) { value_.store(value); }
void Gauge::inc(double value) {
    double expected = value_.load();
    while (!value_.compare_exchange_weak(expected, expected + value)) {}
}
void Gauge::dec(double value) {
    double expected = value_.load();
    while (!value_.compare_exchange_weak(expected, expected - value)) {}
}
double Gauge::value() const { return value_.load(); }

// Histogram
Histogram::Histogram(std::vector<double> buckets) : bucket_bounds_(std::move(buckets)) {
    std::sort(bucket_bounds_.begin(), bucket_bounds_.end());
    bucket_counts_.resize(bucket_bounds_.size(), 0);
}

void Histogram::observe(double value) {
    std::lock_guard lock(mutex_);
    sum_ += value;
    ++count_;
    for (std::size_t i = 0; i < bucket_bounds_.size(); ++i) {
        if (value <= bucket_bounds_[i]) {
            ++bucket_counts_[i];
        }
    }
}

double Histogram::sum() const {
    std::lock_guard lock(mutex_);
    return sum_;
}

std::uint64_t Histogram::count() const {
    std::lock_guard lock(mutex_);
    return count_;
}

std::vector<HistogramBucket> Histogram::buckets() const {
    std::lock_guard lock(mutex_);
    std::vector<HistogramBucket> result;
    result.reserve(bucket_bounds_.size());
    for (std::size_t i = 0; i < bucket_bounds_.size(); ++i) {
        result.push_back({bucket_bounds_[i], bucket_counts_[i]});
    }
    return result;
}

// MetricsRegistry
MetricsRegistry::MetricsRegistry() { init_defaults(); }

void MetricsRegistry::init_defaults() {
    get_or_create("sim_ticks_total", MetricType::Counter, "Total simulation ticks processed");
    get_or_create("sim_tick_duration_seconds", MetricType::Histogram,
                  "Simulation tick duration in seconds");
    get_or_create("sim_routing_duration_seconds", MetricType::Histogram,
                  "Routing recalculation duration");
    get_or_create("sim_packets_total", MetricType::Counter, "Total packets processed");
    get_or_create("sim_packets_dropped_total", MetricType::Counter, "Total packets dropped");
    get_or_create("sim_queue_depth", MetricType::Gauge, "Current queue depth");
    get_or_create("sim_events_processed_total", MetricType::Counter, "Events processed");
    get_or_create("sim_events_dropped_total", MetricType::Counter, "Events dropped");
    get_or_create("sim_node_health", MetricType::Gauge, "Node health (1=healthy, 0=failed)");
    get_or_create("sim_link_health", MetricType::Gauge, "Link health (1=healthy, 0=failed)");

    // Ensure default series exist so Prometheus export shows zeros before first update.
    counter("sim_ticks_total");
    counter("sim_packets_total");
    counter("sim_packets_dropped_total");
    counter("sim_events_processed_total");
    counter("sim_events_dropped_total");
    gauge("sim_queue_depth").set(0);
    histogram("sim_tick_duration_seconds");
    histogram("sim_routing_duration_seconds");
}

MetricFamily& MetricsRegistry::get_or_create(const std::string& name, MetricType type,
                                             const std::string& help) {
    std::lock_guard lock(mutex_);
    auto it = families_.find(name);
    if (it == families_.end()) {
        MetricFamily family;
        family.name = name;
        family.help = help;
        family.type = type;
        auto [inserted, _] = families_.emplace(name, std::move(family));
        return inserted->second;
    }
    return it->second;
}

Counter& MetricsRegistry::counter(const std::string& name, const LabelSet& labels) {
    auto& family = get_or_create(name, MetricType::Counter);
    std::lock_guard lock(mutex_);
    return family.counters[labels];
}

Gauge& MetricsRegistry::gauge(const std::string& name, const LabelSet& labels) {
    auto& family = get_or_create(name, MetricType::Gauge);
    std::lock_guard lock(mutex_);
    return family.gauges[labels];
}

Histogram& MetricsRegistry::histogram(const std::string& name, const LabelSet& labels,
                                      std::vector<double> buckets) {
    auto& family = get_or_create(name, MetricType::Histogram);
    std::lock_guard lock(mutex_);
    auto it = family.histograms.find(labels);
    if (it == family.histograms.end()) {
        auto [inserted, _] = family.histograms.emplace(
            labels, std::make_unique<Histogram>(std::move(buckets)));
        return *inserted->second;
    }
    return *it->second;
}

std::string MetricsRegistry::export_prometheus() const {
    std::lock_guard lock(mutex_);
    std::ostringstream out;

    for (const auto& [name, family] : families_) {
        out << "# HELP " << name << " " << family.help << "\n";
        switch (family.type) {
        case MetricType::Counter:
            out << "# TYPE " << name << " counter\n";
            for (const auto& [labels, counter] : family.counters) {
                out << name;
                if (!labels.labels.empty()) {
                    out << "{";
                    bool first = true;
                    for (const auto& [k, v] : labels.labels) {
                        if (!first)
                            out << ",";
                        out << k << "=\"" << v << "\"";
                        first = false;
                    }
                    out << "}";
                }
                out << " " << counter.value() << "\n";
            }
            break;
        case MetricType::Gauge:
            out << "# TYPE " << name << " gauge\n";
            for (const auto& [labels, gauge] : family.gauges) {
                out << name;
                if (!labels.labels.empty()) {
                    out << "{";
                    bool first = true;
                    for (const auto& [k, v] : labels.labels) {
                        if (!first)
                            out << ",";
                        out << k << "=\"" << v << "\"";
                        first = false;
                    }
                    out << "}";
                }
                out << " " << gauge.value() << "\n";
            }
            break;
        case MetricType::Histogram:
            out << "# TYPE " << name << " histogram\n";
            for (const auto& [labels, hist] : family.histograms) {
                for (const auto& bucket : hist->buckets()) {
                    out << name << "_bucket{le=\"" << bucket.le << "\"} " << bucket.count << "\n";
                }
                out << name << "_sum " << hist->sum() << "\n";
                out << name << "_count " << hist->count() << "\n";
            }
            break;
        }
    }
    return out.str();
}

void MetricsRegistry::export_csv(const std::string& path) const {
    std::lock_guard lock(mutex_);
    std::ofstream file(path);
    file << "metric,labels,value\n";
    for (const auto& [name, family] : families_) {
        for (const auto& [labels, counter] : family.counters) {
            file << name << ",," << counter.value() << "\n";
        }
        for (const auto& [labels, gauge] : family.gauges) {
            file << name << ",," << gauge.value() << "\n";
        }
    }
}

void MetricsRegistry::record_tick_duration(double seconds) {
    counter("sim_ticks_total").inc();
    histogram("sim_tick_duration_seconds").observe(seconds);
}

void MetricsRegistry::record_routing_time(double seconds) {
    histogram("sim_routing_duration_seconds").observe(seconds);
}

void MetricsRegistry::record_packet_flow(bool success) {
    counter("sim_packets_total").inc();
    if (!success)
        counter("sim_packets_dropped_total").inc();
}

void MetricsRegistry::record_queue_depth(double depth) {
    gauge("sim_queue_depth").set(depth);
}

void MetricsRegistry::set_node_health(NodeId node, bool healthy) {
    LabelSet labels;
    labels.labels["node_id"] = std::to_string(node);
    gauge("sim_node_health", labels).set(healthy ? 1.0 : 0.0);
}

void MetricsRegistry::set_link_health(EdgeId edge, bool healthy) {
    LabelSet labels;
    labels.labels["edge_id"] = std::to_string(edge);
    gauge("sim_link_health", labels).set(healthy ? 1.0 : 0.0);
}

void MetricsRegistry::reset() {
    {
        std::lock_guard lock(mutex_);
        families_.clear();
    }
    init_defaults();
}

} // namespace sim::metrics
