    # MDP Benchmarks
    
    This document contains benchmark and profiling results for the first working version of ExchangeSim's market data platform. The goal is to establish a performance baseline for the feed handler and direct database writes before introducing the tickerplant and Aeron IPC.
    
    ## Benchmarks
    
    Both benchmarks replay a recorded Coinbase `market_trades` fixture containing 290 messages encompassing 928 BTC-USD and ETH-USD trades, with 10 single-threaded repetitions using Google Benchmark.
    
    - **Parser (Micro Benchmark):** JSON decoding, instrument lookup, timestamp parsing, and trade normalization.
    - **MarketFeed (Macro Benchmark):** Parser execution, sequence tracking, feed lifecycle, and submission to an in-memory sink.
    
    | Benchmark | CPU time/message | Messages/s | Trades/s | CPU time CV |
    |---|---:|---:|---:|---:|
    | Parser — Run 1 | 2.518 µs | 397,141 | 1,270,852 | 0.30% |
    | Parser — Run 2 | 2.513 µs | 397,994 | 1,273,582 | 0.29% |
    | MarketFeed replay | 2.522 µs | 396,527 | 1,268,887 | 0.39% |
    
    MarketFeed replay performs within the variation of the standalone parser runs. Both benchmarks repeatedly replay a small, preloaded fixture, favoring warm caches and excluding network and database I/O. These results are specific to that workload. CPU time per message is averaged over the entire fixture.
    
    ## Live Ingestion
    
    I ran the feed handler against Coinbase twice on December 29, 2026, with trades written directly to TimescaleDB.
    
    | Metric | Trial | Sustained run |
    |---|---:|---:|
    | Duration | 6 min | 3h 19m |
    | Messages received | 1,593 | 53,228 |
    | Trades inserted | 3,578 | 118,684 |
    | Committed batches | 1,230 | 41,267 |
    | Observed sequence gaps | 0 | 0 |
    | Failed or uncertain batches | 0 | 0 |
    | Duplicate conflicts | 0 | 0 |
    
    Each market trade message is committed in one transaction; the received message count also includes heartbeats and subscription replies.
    
    The sustained run averaged 9.9 trades per second before a WebSocket disconnect. Reconnection and recovery are not yet implemented. The results reflect observed market traffic, not maximum pipeline capacity.
    
    ### Latency
    
    Measurements for the 41,267 committed batches in the sustained run:
    
    | Stage | Mean | p50 | p95 | p99 | Max |
    |---|---:|---:|---:|---:|---:|
    | Parsing | 14.36 µs | 13.03 µs | 26.15 µs | 40.78 µs | 834.10 µs |
    | Persistence<br>(database writes) | 1.702 ms | 1.598 ms | 2.732 ms | 4.249 ms | 31.462 ms |
    | Receive-to-commit<br>(total) | 1.717 ms | 1.612 ms | 2.751 ms | 4.270 ms | 31.477 ms |
    
    Persistence accounts for roughly 99% of mean receive-to-commit latency, including database-client operations and transaction round trips. Separating the writer allows the feed handler to keep reading but doesn't make the transactions themselves faster. The next step is to test batching multiple messages per transaction.
    
    Live latency measures elapsed time, whereas the replay benchmark reports CPU time, so the parsing results aren't directly comparable. Receive-to-commit begins after the WebSocket read returns, excluding exchange-to-host network latency. Percentiles use the nearest-rank method.
    
    ## CPU Profiling
    
    I profiled the pipeline on December 30, 2026, using Linux `perf`, `bpftrace`, and FlameGraph.
    
    Timestamp conversion is the largest parser CPU hotspot: roughly 79% of samples were directly attributed to it, with another 5.5% inferred from incomplete stacks. The parser uses `std::ispanstream` and `std::chrono::parse`.
    
    ```mermaid
    pie showData
        title Parser CPU samples by operation (%)
        "Timestamp parsing (including inferred samples)" : 84.76
        "JSON parsing and traversal" : 7.42
        "Fixed-point conversion" : 3.58
        "Other" : 4.24
    ```
    
    During the 180-second live profile (1,714 trades), PostgreSQL accounted for 311 of the 362 attributed on-CPU samples. Only 51 came from the feed handler, too few for detailed hotspot analysis. The profile also excludes time spent blocked on I/O.
    
    ## Future Benchmarks
    
    For the next phase, I plan to evaluate:
    
    - Parser performance across larger and more varied fixtures.
    - Pipeline throughput, latency, and CPU activity under controlled load.
    - Database batching, backpressure, and recovery.
    
    ## Reproducing the Benchmarks
    
    ### Environment
    
    | Component | Configuration |
    |---|---|
    | CPU | Intel Core i7-13700K, 24-vCPU KVM guest |
    | Memory | 31 GiB |
    | OS | Ubuntu 26.04.1 LTS, kernel 7.0.0-48 |
    | Compiler | GCC 15.2.0 |
    | Build | Release, C++26 |
    | Framework | Google Benchmark 1.10.0 |
    
    Live profiling used the RelWithDebInfo Docker image with frame pointers.
    
    From the repository root, with a C++26 compiler, CMake 3.30+, and `VCPKG_ROOT` configured:
    
    ```sh
    cmake -S mdp -B mdp/build/benchmark \
        -DCMAKE_BUILD_TYPE=Release \
        -DBUILD_BENCHMARKS=ON \
        -DBUILD_TESTING=OFF
    
    cmake --build mdp/build/benchmark --target mdp_benchmarks
    
    ./mdp/build/benchmark/benchmarks/mdp_benchmarks \
        --benchmark_repetitions=10
    ```\
    
    To profile the parser, make a second Release build in `mdp/build/profiling` with `-DCMAKE_CXX_FLAGS=-g`, then run this (it needs `kernel.perf_event_paranoid` at 1 or lower):
    
    ```sh
    perf record -e cpu-clock -F 997 --call-graph dwarf,16384 \
        -o mdp/build/profiling/perf.data -- \
        taskset -c 4 ./mdp/build/profiling/benchmarks/mdp_benchmarks \
        --benchmark_filter=ParserDecode_MarketTrades --benchmark_min_time=15s
    ```
    
    Parser samples are grouped mainly by the `Parser::decode` source line they fall in. The live pipeline was sampled separately with `bpftrace` at 999 Hz.
    
    The live latency runs and the parser and MarketFeed profiles used an instrumented working tree. That instrumentation, including an optional counter check per trade in the parser, is not part of the current feed handler.
    
    Hardware performance counters were unavailable in the KVM guest.