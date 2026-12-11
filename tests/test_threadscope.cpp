#include <cassert>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

#include "threadscope/threadscope.hpp"

int main() {
    // 1. Consistent lock ordering + multithreaded contention stress test
    threadscope::DiagnosticsRegistry reg;
    threadscope::TracedMutex<> m_a("A", reg);
    threadscope::TracedMutex<> m_b("B", reg);

    std::vector<std::thread> workers;
    for (int t = 0; t < 4; ++t) {
        workers.emplace_back([&] {
            for (int i = 0; i < 50; ++i) {
                std::lock_guard<threadscope::TracedMutex<>> lk1(m_a);
                std::lock_guard<threadscope::TracedMutex<>> lk2(m_b);
            }
        });
    }
    for (auto& w : workers) {
        w.join();
    }
    assert(reg.stats_for("A").acquisitions == 200);
    assert(reg.stats_for("B").acquisitions == 200);
    assert(reg.has_lock_cycle() == false);

    // 2. Lock-order inversion (A->B then B->A) cycle detection
    threadscope::DiagnosticsRegistry cycle_reg;
    threadscope::TracedMutex<> x("X", cycle_reg);
    threadscope::TracedMutex<> y("Y", cycle_reg);
    {
        std::lock_guard<threadscope::TracedMutex<>> lk1(x);
        std::lock_guard<threadscope::TracedMutex<>> lk2(y);
    }
    {
        std::lock_guard<threadscope::TracedMutex<>> lk1(y);
        std::lock_guard<threadscope::TracedMutex<>> lk2(x);
    }
    assert(cycle_reg.has_lock_cycle() == true);

    std::cout << "ThreadScope tests passed.\n";
    return 0;
}
