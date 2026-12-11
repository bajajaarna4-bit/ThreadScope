# ThreadScope

**Modern C++20 concurrency diagnostics framework: mutex contention tracking, wait-time telemetry, and lock-order cycle detection.**

> ThreadScope detects **potential deadlock cycles** in observed lock-acquisition order; it does not claim to prove data-race freedom.

## Build & Test

```bash
cmake -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

## License

MIT — see [LICENSE](LICENSE).
