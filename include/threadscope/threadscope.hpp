#pragma once

#include <chrono>
#include <cstdint>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace threadscope {

struct LockEvent {
    std::uint64_t thread_hash{0};
    std::string mutex_name;
    std::int64_t wait_ns{0};
    std::int64_t timestamp_ns{0};
    bool acquired{true};
};

struct ContentionStats {
    std::uint64_t acquisitions{0};
    std::int64_t total_wait_ns{0};
    std::int64_t max_wait_ns{0};
};

/// Thread-safe concurrency diagnostics registry.
/// Tracks mutex contention wait times and builds a lock-order graph to detect
/// potential deadlock cycles (distinct from data-race freedom proof).
class DiagnosticsRegistry {
public:
    void record_acquire(const std::string& mutex_name, std::int64_t wait_ns) {
        const auto tid = std::hash<std::thread::id>{}(std::this_thread::get_id());
        const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
        std::lock_guard<std::mutex> lk(mu_);
        auto& held = held_by_thread_[tid];
        for (const auto& prev : held) {
            if (prev != mutex_name) {
                lock_edges_[prev].insert(mutex_name);
            }
        }
        held.push_back(mutex_name);

        auto& st = stats_[mutex_name];
        ++st.acquisitions;
        st.total_wait_ns += wait_ns;
        if (wait_ns > st.max_wait_ns) {
            st.max_wait_ns = wait_ns;
        }
        timeline_.push_back(LockEvent{tid, mutex_name, wait_ns, now, true});
    }

    void record_release(const std::string& mutex_name) {
        const auto tid = std::hash<std::thread::id>{}(std::this_thread::get_id());
        const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
        std::lock_guard<std::mutex> lk(mu_);
        auto& held = held_by_thread_[tid];
        for (auto it = held.rbegin(); it != held.rend(); ++it) {
            if (*it == mutex_name) {
                held.erase(std::next(it).base());
                break;
            }
        }
        timeline_.push_back(LockEvent{tid, mutex_name, 0, now, false});
    }

    /// Detect cycles in the observed lock-acquisition order graph.
    [[nodiscard]] bool has_lock_cycle() const {
        std::lock_guard<std::mutex> lk(mu_);
        std::unordered_map<std::string, int> state;  // 0=unvisited, 1=visiting, 2=done
        for (const auto& [node, _] : lock_edges_) {
            if (state[node] == 0 && dfs_cycle(node, state)) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] ContentionStats stats_for(const std::string& mutex_name) const {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = stats_.find(mutex_name);
        return it == stats_.end() ? ContentionStats{} : it->second;
    }

    [[nodiscard]] std::string export_json() const {
        std::lock_guard<std::mutex> lk(mu_);
        std::ostringstream os;
        os << "{\n  \"lock_cycle_detected\": " << (has_lock_cycle_unlocked() ? "true" : "false")
           << ",\n  \"timeline_events\": " << timeline_.size() << "\n}";
        return os.str();
    }

private:
    bool dfs_cycle(const std::string& u, std::unordered_map<std::string, int>& state) const {
        state[u] = 1;
        auto it = lock_edges_.find(u);
        if (it != lock_edges_.end()) {
            for (const auto& v : it->second) {
                if (state[v] == 1) {
                    return true;
                }
                if (state[v] == 0 && dfs_cycle(v, state)) {
                    return true;
                }
            }
        }
        state[u] = 2;
        return false;
    }

    bool has_lock_cycle_unlocked() const {
        std::unordered_map<std::string, int> state;
        for (const auto& [node, _] : lock_edges_) {
            if (state[node] == 0 && dfs_cycle(node, state)) {
                return true;
            }
        }
        return false;
    }

    mutable std::mutex mu_;
    std::unordered_map<std::uint64_t, std::vector<std::string>> held_by_thread_;
    std::unordered_map<std::string, std::unordered_set<std::string>> lock_edges_;
    std::unordered_map<std::string, ContentionStats> stats_;
    std::vector<LockEvent> timeline_;
};

/// Instrumented mutex wrapper compatible with std::lock_guard / std::unique_lock.
template <typename Mutex = std::mutex>
class TracedMutex {
public:
    TracedMutex(std::string name, DiagnosticsRegistry& registry)
        : name_(std::move(name)), registry_(registry) {}

    void lock() {
        const auto t0 = std::chrono::steady_clock::now();
        mu_.lock();
        const auto t1 = std::chrono::steady_clock::now();
        const auto wait_ns =
            std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
        registry_.record_acquire(name_, wait_ns);
    }

    void unlock() {
        registry_.record_release(name_);
        mu_.unlock();
    }

private:
    std::string name_;
    DiagnosticsRegistry& registry_;
    Mutex mu_;
};

}  // namespace threadscope
