# Market Data Platform

Two processes make up the market data platform.

The **secmaster loader** (Python, `secmaster/`) turns subscriptions into instruments. For each enabled subscription that doesn't have an instrument yet, it looks the pair up in Coinbase's products API and stores its price and size scales. Pairs that Coinbase doesn't list as tradable spot products stay pending. It's safe to re-run, and it exits when it's done.

The **feed handler** (C++26, `apps/`, `vendor/coinbase/`, `feedhandler/`) loads the instruments once at startup, connects to Coinbase over a TLS WebSocket (Boost.Beast) and subscribes to `market_trades` and `heartbeats`. Each frame is decoded with simdjson and written in one transaction: `BEGIN`, an `INSERT` per trade, `COMMIT`.

One frame in the feed handler's log (December 9 build; current master prints a shorter format):

```text
seq=502 ts_sent=2026-12-16 01:18:09.803478516 trades=1
  BTC-USD 1188243922 2026-12-16 01:18:09.701221000 44455.050 0.000568110
  latency_us=1321 trades=1
```

```mermaid
%%{init: {"flowchart": {"wrappingWidth": 400}}}%%
flowchart LR
    cbrest["<b>Coinbase REST</b><br/>[External System]<br/>products API"]
    cbws["<b>Coinbase WebSocket</b><br/>[External System]<br/>market_trades, heartbeats"]

    subgraph loaderc["Secmaster Loader [Container: Python, runs once]"]
        resolver["<b>Coinbase resolver</b><br/>[Component]<br/>fetch product, derive scales"]
    end

    subgraph fhc["Feed Handler [Container: C++26 process, single thread]"]
        subgraph feed["coinbase::Feed"]
            ws["<b>WebSocketConn</b><br/>[Component]<br/>TCP, TLS, WebSocket<br/>on Boost.Beast"]
            parser["<b>Parser</b><br/>[Component]<br/>simdjson decode, fixed-point,<br/>aggressor side, ts_recv"]
        end
        writer["<b>Trade writer</b><br/>[Component: main loop]<br/>BEGIN, INSERT per trade<br/>ON CONFLICT DO NOTHING, COMMIT"]
    end

    db[("<b>exchangesim_marketdata</b><br/>[TimescaleDB]<br/>instruments, trades")]

    cbrest --> resolver
    resolver -- "instruments" --> db
    db -- "instrument map,<br/>at startup" --> parser
    cbws -- "JSON frames" --> ws
    ws --> parser
    parser -- "trades" --> writer
    writer -- "one transaction<br/>per frame" --> db

    classDef comp fill:#dde8f7,stroke:#333,color:#000
    classDef external fill:#eeeeee,stroke:#999,stroke-dasharray:5 5,color:#333
    classDef store fill:#ffffff,stroke:#333,color:#000
    class resolver,ws,parser,writer comp
    class cbws,cbrest external
    class db store
    style loaderc fill:#ffffff,stroke:#333
    style fhc fill:#ffffff,stroke:#333
    style feed fill:#f7f9fc,stroke:#777,stroke-dasharray:4 3
```

`tickerplant/` and `proto/` are stubs for [Stage 2](#stage-2-target).

## Design

### Fixed-point prices and sizes

Integers keep prices exact: a binary double can't represent values like 0.01 exactly, and comparisons and sums drift.

Prices and sizes are integers with a per-instrument scale: a stored value `v` means `v × 10^-scale`. The scale is the number of decimals in Coinbase's increment plus one spare digit, so BTC-USD's `0.01` tick gives a price scale of 3.

Parsing never touches floating point. Drop the dot, pad zeros up to the scale, parse the digits: `"97000.5"` at scale 3 becomes `97000500`. A value with too many decimals is skipped, not rounded. The `trades_decimal` view converts back to decimals for reading.

### Trade side

Coinbase's `market_trades` reports the maker's side. The parser flips it and stores the aggressor's side (the order that took liquidity), so a trade's side means the same thing whichever venue it came from.

### Timestamps

Both timestamps are nanoseconds since the Unix epoch. `ts_event` is Coinbase's trade time. `ts_recv` is when the feed handler finished reading the frame, taken from the system clock after TLS and WebSocket decoding. It's an application timestamp, not a kernel or NIC one, and every trade in a frame shares it.

### Replay deduplication

Coinbase replays recent trades every time you subscribe, so a restarted feed handler sees trades it already stored. That's why `trades` has a unique key on `(instrument_id, trade_id, ts_event)` and the insert uses `ON CONFLICT DO NOTHING`. Across at least 8 feed handler runs on my dev VM, the 994,821 stored trades have no duplicates. Trades missed while the feed handler was down are lost unless the snapshot happens to cover them.

### Timeouts and shutdown

Statements time out after 5 seconds (`statement_timeout`, enforced by the server). The process then exits and Compose restarts it. That doesn't help with a silent network stall, and WebSocket reads have no timeout at all.

`SIGINT` and `SIGTERM` request shutdown between frames. During normal operation, heartbeats usually allow the flag to be checked within about a second. Blocking I/O can delay shutdown.

## Performance

Measured from completion of frame decoding to the database commit returning, including formatting and printing every trade to stdout. The sample is 229,217 frames from 8 runs between December 10 and 16, 2026, on a December 9 build (before the `Feed` refactor), with live BTC-USD and ETC-USD. The host is a KVM guest with 24 vCPUs and 31 GiB of RAM (i7-13700K, Ubuntu 26.04).

| Frames | Count | p50 | p90 | p99 |
|---|---|---|---|---|
| All | 229,217 | 1,601 µs | 2,387 µs | 4,116 µs |
| One trade | 110,513 | 1,441 µs | 1,857 µs | 2,261 µs |
| More than one trade | 118,704 | 1,812 µs | 2,795 µs | 4,932 µs |

Each run opens with a snapshot frame of about 100 trades that takes 13–20 ms; those are in the last row. Decoding alone is about 10–13 µs per frame (bpftrace).

I haven't separated the stdout time from the database time yet. Once the tickerplant lands I'll re-measure to the same commit point.

![On-CPU flamegraph of the feed handler and Postgres during ingest](../docs/img/coinbase-data-injest-bpftrace.svg)

On-CPU flamegraph of the feed handler and Postgres during ingest. It shows CPU work only, not time spent waiting on the database.

## Build and test

The Docker image is the reference build (Ubuntu 26.04, GCC, vcpkg):

```sh
docker compose build feedhandler
```

Outside Docker you need a C++26 compiler, CMake 3.30+ and vcpkg with `VCPKG_ROOT` set:

```sh
cmake -S mdp -B mdp/build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build mdp/build
```

Loader tests, against recorded Coinbase product responses:

```sh
cd mdp/secmaster
pip install -e '.[test]'
pytest
```

## Limitations

- **No reconnect:** a connection error kills the process and Compose restarts it. A silent stall isn't detected.
- **No gap detection:** `sequence_num` is parsed but never checked.
- **Writes block reads:** the transaction runs on the thread that reads the WebSocket.
- **Silent drops:** trades for unknown products, or with too many decimals, are skipped without a log line.
- **Noisy stdout:** every trade is printed.
- **No C++ tests yet.**

## Stage 2 target

Not built. Each venue gets its own feed handler process, which sends trade batches to a tickerplant over a socket. The tickerplant sequences them, logs them, then fans them out to a batched TimescaleDB writer and the backend.

```mermaid
%%{init: {"flowchart": {"wrappingWidth": 400}}}%%
flowchart LR
    feeds["<b>Exchange feeds</b><br/>[External Systems]<br/>Coinbase, Databento"]

    subgraph fhs["Feed Handlers [Containers: one C++ process per venue]"]
        fha["<b>Coinbase feed handler</b><br/>MarketFeed&lt;coinbase::Feed&gt;<br/>connect, decode, normalize"]
        fhb["<b>Databento feed handler</b><br/>MarketFeed&lt;databento::Feed&gt;<br/>connect, decode, normalize"]
    end

    subgraph tp["Tickerplant [Container: C++ process]"]
        seq["<b>Sequencer loop</b><br/>[Component: single thread]<br/>timestamp + global seq"]
        log["<b>Log writer</b><br/>[Component]<br/>append before publish"]
        fan["<b>Fan-out publisher</b><br/>[Component]<br/>subscriber registry"]
    end

    tplog["<b>TP log</b><br/>[Append-only file]<br/>replay on restart, daily roll"]
    tsw["<b>TimescaleDB writer</b><br/>[Subscriber]<br/>batched inserts"]
    backend["<b>Spring Boot backend</b><br/>[Subscriber]<br/>last-price cache"]
    db[("<b>exchangesim_marketdata</b><br/>[TimescaleDB]<br/>hypertables")]

    feeds --> fha & fhb
    fha -- "trade batches [socket]" --> seq
    fhb -- "trade batches [socket]" --> seq
    seq -- "1. append" --> log
    log --> tplog
    seq -- "2. publish" --> fan
    fan --> tsw
    fan --> backend
    tsw --> db
    backend -- "history [SQL]" --> db

    classDef comp fill:#dde8f7,stroke:#888,stroke-dasharray:5 5,color:#000
    classDef external fill:#eeeeee,stroke:#999,stroke-dasharray:5 5,color:#333
    classDef logc fill:#fdf2c4,stroke:#888,stroke-dasharray:5 5,color:#000
    classDef sub fill:#e3f1dc,stroke:#888,stroke-dasharray:5 5,color:#000
    classDef store fill:#ffffff,stroke:#333,color:#000
    class fha,fhb,seq,log,fan comp
    class feeds external
    class tplog logc
    class tsw,backend sub
    class db store
    style fhs fill:#ffffff,stroke:#555,stroke-dasharray:6 4
    style tp fill:#ffffff,stroke:#555,stroke-dasharray:6 4
```

Later: a Disruptor ring buffer inside the tickerplant and an in-memory C++ subscriber for recent data.
