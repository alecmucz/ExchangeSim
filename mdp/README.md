# Market Data Platform

The market data platform (MDP) serves as the foundation of ExchangeSim, responsible for ingesting, normalizing, and persisting market data from external venues.

The current implementation uses a C++26 feed handler built around a reusable source/sink architecture, supporting live Coinbase spot trades while allowing additional data sources and sinks to be integrated independently in the future.

## Architecture

The current implementation consists of two processes: a temporary security master loader responsible for instrument initialization, and a feed handler responsible for continuous market data ingestion.

![Current market data architecture](../docs/imgs/mdp-current.png)

### Components

| Component | Responsibility |
|---|---|
| `MarketFeed` | Generic ingestion pipeline that composes a source and sink, coordinating their lifecycles and the ingestion loop. |
| `MarketDataSource` | C++ concept defining the contract for venue-specific market data sources. |
| `MarketDataSink` | C++ concept defining the contract for consuming normalized market data. |
| Coinbase Feed | Implements the source contract, handling WebSocket connectivity and venue-specific data normalization. |
| `TradeWriter` | Implements the sink contract, persisting normalized trades to TimescaleDB using prepared SQL statements and transactions. |
| `DebugSink` | Implements the sink contract for inspecting normalized market data without database persistence. |
| TimescaleDB | Stores the instrument catalog, market data subscriptions, and historical trades. |
| Security Master Loader | Resolves configured subscriptions into instrument records and associated metadata. |

## Design

### Source/Sink Abstraction

`MarketFeed` is implemented as a class template constrained by the `MarketDataSource` and `MarketDataSink` concepts. Source and sink implementations can be composed at compile time, keeping venue-specific logic and persistence logic separate from the ingestion pipeline.

### Instrument Management

The security master loader resolves configured subscriptions against the venue's instrument catalog and stores the corresponding instrument metadata in PostgreSQL. The feed handler loads this metadata at startup. Python implementation is temporary and will be reimplemented within the java backend.

### Data Normalization

Prices and quantities are represented as fixed-point integers using per-instrument precision scales. Decimal values are parsed directly into integers without floating-point conversions.

Trades are normalized into a common representation containing instrument identifiers, trade identifiers, prices, quantities, trade sides, and timestamps.

Two timestamps are recorded:

- `ts_event` — the trade timestamp provided by the venue.
- `ts_recv` — the local timestamp recorded after receiving the WebSocket message.

### Persistence

The current database sink uses prepared SQL statements and commits one transaction per non-empty trade batch.

Duplicate trades are handled through a database uniqueness constraint on `(instrument_id, trade_id, ts_event)`.

The `trades_decimal` database view exposes stored fixed-point prices and quantities in a human-readable decimal format.

### Lifecycle and Sequence Tracking

The feed handler manages source and sink initialization, ingestion, and shutdown through a common lifecycle.

Coinbase message sequence numbers are tracked across trade and heartbeat channels to identify gaps and out-of-order messages. Sequence statistics are reported upon shutdown.

## Testing & Performance

### Unit Testing

Unit tests are implemented using GoogleTest, covering:

- Source and sink lifecycle management.
- Trade batch processing and submission.
- Connection, ingestion, and persistence failure handling.
- Shutdown behavior.
- Coinbase sequence tracking and gap detection.

### Benchmarking

Google Benchmark and live ingestion measurements were used to establish a performance baseline for the current implementation.

| Benchmark | Result |
|---|---|
| Coinbase parser replay | ~1.27 million trades/s |
| MarketFeed replay | ~1.27 million trades/s |
| Sustained live ingestion | 118,684 trades over 3h 19m |
| Receive-to-commit latency (p50) | 1.61 ms |
| Receive-to-commit latency (p99) | 4.27 ms |

Replay benchmarks isolate application processing from network and database I/O. Live latency measurements capture the time between receiving a WebSocket message and completing its database transaction.

Profiling identified synchronous database persistence as the primary latency bottleneck, accounting for approximately 99% of mean receive-to-commit latency. These results motivate the transition toward asynchronous event publication and independent database persistence.

For the complete benchmark methodology, results, profiling analysis, and test environment, see the [Benchmark Report](benchmarks/README.md).

## Build & Run

All commands below are executed from the repository root.

### Docker Compose

Docker provides the reference build environment using Ubuntu 26.04, GCC, CMake, and vcpkg.

Follow the [repository setup instructions](../README.md#getting-started) to initialize the database and configure market data subscriptions.

Build and start the feed handler and its dependencies:

```bash
docker compose up -d --build feedhandler
```

### Example Run

View the feed handler logs:

```bash
docker compose logs --no-color feedhandler
```

Output from a 30-second live ingestion run on January 1, 2027 (UTC):

```text
feedhandler-1  | loaded 2 instruments: BTC-USD=1 ETH-USD=3
feedhandler-1  | TCP Handshake Established
feedhandler-1  | SSL/TLS Handshake Established
feedhandler-1  | WebSocket Handshake Established
feedhandler-1  | Coinbase sequence: highest 118, 0 gaps (0 numbers skipped), 0 out of order
feedhandler-1  | FeedHandler Shutdown
```

Database queries performed approximately 15 seconds apart during the same run showed the following trade counts since the start of the run:

| Instrument | 03:02:52 UTC | 03:03:07 UTC |
|---|---:|---:|
| BTC-USD | 184 | 296 |
| ETH-USD | 23 | 41 |

Stop the feed handler:

```bash
docker compose stop feedhandler
```

### Security Master Loader

The security master loader runs as a one-shot service before the feed handler starts.

```bash
docker compose logs --no-color secmaster-loader
```

Example output from instrument initialization on December 29, 2026:

```text
secmaster-loader-1  | 1 pending
secmaster-loader-1  | loaded   coinbase ETH-USD  price_scale=3 size_scale=9
secmaster-loader-1  | done: 1 loaded, 0 existed, 0 skipped
```

### Native Build

Requirements:

- A C++26-compatible compiler
- CMake 3.30+
- vcpkg, with `VCPKG_ROOT` configured

Project dependencies are managed through the vcpkg manifest.

```bash
cmake -S mdp -B mdp/build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build mdp/build
```

To run the feed handler outside Docker, configure `MARKETDATA_DSN` with the connection string for an initialized market data database.

```bash
./mdp/build/apps/feedhandler_coinbase
```

### Running Unit Tests

Unit tests are enabled by default and registered with CTest.

```bash
ctest --test-dir mdp/build --output-on-failure
```

For instructions on building and running benchmarks, see the [Benchmark Report](benchmarks/README.md).

## Current Limitations

- **Synchronous persistence:** Database transactions block the ingestion loop, preventing the feed handler from processing subsequent messages until the transaction completes.
- **Connection recovery:** Automatic reconnection is not implemented within the feed handler. Docker Compose restarts the process following a failure.
- **Gap recovery:** Sequence gaps are detected and reported, but missing market data is not automatically recovered.
- **Network timeouts:** Blocking WebSocket reads can delay shutdown, and silent connection stalls are not currently detected.
- **Instrument management:** Instrument metadata is loaded at startup. Changes to subscriptions require restarting the feed handler.

## Next Steps

The next phase of development focuses on separating market data ingestion, sequencing, distribution, and persistence into independent components.

![Target market data architecture](../docs/imgs/mdp-target.png)

- Introduce asynchronous market data publication using Aeron IPC and Simple Binary Encoding (SBE).
- Implement a tickerplant that sequences normalized market data from multiple feed handlers and publishes a canonical event stream.
- Introduce independent database persistence with batched writes.
- Record and replay market data using Aeron Archive.
- Extend venue support, beginning with Databento for equities.

The existing source/sink abstraction provides the foundation for this transition, allowing direct database persistence to be replaced by an Aeron publisher without restructuring the core ingestion pipeline.