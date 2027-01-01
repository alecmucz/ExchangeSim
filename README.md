# ExchangeSim

ExchangeSim is a paper trading application in development for cryptocurrency and equities. I started this project out of an interest in system design and high-performance applications, with financial markets as a natural fit to explore both.

Development is currently focused on the market data platform, which uses a C++26 feed handler to stream and normalize live trade data from Coinbase and persist it in TimescaleDB.

## Architecture

### Current Implementation

The feed handler separates venue-specific data sources from data sinks through a reusable `MarketFeed` abstraction. A temporary Python security master loader resolves instruments before ingestion begins.

![Current market data architecture](docs/imgs/mdp-current.png)

## Project Status

| Component | Description | Status |
|---|---|---|
| [Market Data Platform](mdp/) | Live market data ingestion, normalization, and persistence | Coinbase Support |
| [Database Schemas](schemas/postgres/) | PostgreSQL and TimescaleDB schemas | Market Data Schemas |
| [Backend](backend/) | Java / Spring Boot application | Initial scaffolding (Planned) |
| Frontend | Paper trading interface | Initial scaffolding (Planned) |
| Trading Engine | Order Book Management + Trade Execution | Initial scaffolding (Planned) |

## Performance & Testing

Unit tests are implemented using GoogleTest. Google Benchmark was used to establish a performance baseline for the market data platform before introducing the tickerplant and asynchronous event publication.

| Benchmark | Result |
|---|---|
| Parser replay throughput | ~1.27 million trades/s |
| Live ingestion | 118,684 trades over 3h 19m |
| Receive-to-commit latency (p50) | 1.61 ms |
| Receive-to-commit latency (p99) | 4.27 ms |

Database persistence accounted for approximately 99% of mean receive-to-commit latency, motivating the separation of ingestion and persistence in the next phase of development.

Replay benchmarks exclude network and database I/O. For benchmark methodology, profiling results, and environment details, see the [Benchmark Report](mdp/benchmarks/README.md).

## Getting Started

The current implementation can be run locally using Docker Compose.

### Setup

Clone the repository and configure `POSTGRES_USER` and `POSTGRES_PASS` in `.env`.

```bash
git clone https://github.com/alecmucz/ExchangeSim.git
cd ExchangeSim
cp .env.example .env
```

Start the database and configure market data subscriptions:

```bash
docker compose up -d --wait db

docker compose exec -T db sh -c 'psql -U "$POSTGRES_USER" -d exchangesim_marketdata' <<'SQL'
INSERT INTO subscriptions (venue, base_asset)
VALUES ('coinbase', 'BTC'), ('coinbase', 'ETH')
ON CONFLICT DO NOTHING;
SQL
```

Build and start the market data platform:

```bash
docker compose up -d --build
```

### View Market Data

Query the latest BTC-USD and ETH-USD trades stored in TimescaleDB:

```bash
docker compose exec -T db sh -c 'psql -U "$POSTGRES_USER" -d exchangesim_marketdata' <<'SQL'
(SELECT * FROM trades_decimal WHERE symbol = 'BTC-USD' ORDER BY time DESC LIMIT 5)
UNION ALL
(SELECT * FROM trades_decimal WHERE symbol = 'ETH-USD' ORDER BY time DESC LIMIT 5)
ORDER BY time DESC;
SQL
```

Example output from a live ingestion run on January 1, 2027 (UTC):

```text
             time              | symbol  |  trade_id  |  price   |    size    | side
-------------------------------+---------+------------+----------+------------+------
 2027-01-01 03:03:08.430715+00 | BTC-USD | 1208363979 | 49315.15 | 0.00020477 | buy
 2027-01-01 03:03:08.430715+00 | BTC-USD | 1208363980 | 49315.15 | 0.00178208 | buy
 2027-01-01 03:03:08.177436+00 | BTC-USD | 1208363978 | 49315.15 | 0.00403916 | buy
 2027-01-01 03:03:08.177436+00 | BTC-USD | 1208363976 | 49315.15 | 0.00309128 | buy
 2027-01-01 03:03:08.177436+00 | BTC-USD | 1208363977 | 49315.15 |  0.0031438 | buy
 2027-01-01 03:03:05.045495+00 | ETH-USD |  867097794 |  1594.17 | 0.44945806 | sell
 2027-01-01 03:03:05.035194+00 | ETH-USD |  867097793 |  1594.34 |       0.47 | sell
 2027-01-01 03:03:05.032886+00 | ETH-USD |  867097791 |  1594.36 | 0.00125443 | sell
 2027-01-01 03:03:05.032886+00 | ETH-USD |  867097792 |  1594.36 | 1.47906027 | sell
 2027-01-01 03:03:03.520412+00 | ETH-USD |  867097790 |  1594.36 |   0.134976 | sell
(10 rows)
```

For additional configuration, build instructions, and implementation details, see the [Market Data Platform documentation](mdp/README.md).

## Roadmap

- Asynchronous market data publication and sequencing using Aeron IPC and SBE.
- Independent database persistence with batched writes and market data replay.
- Spring Boot backend and React-based market data console.
- Additional market data venues, beginning with Databento for equities.
- Simulated accounts, order management, and trade execution.
- Automated testing, CI/CD, deployment, and system observability.

### Target Architecture

The next phase of development focuses on decoupling market data ingestion from persistence. A tickerplant will sequence events from multiple venues and publish a shared event stream over Aeron IPC, allowing downstream services to consume market data independently.

![Target market data architecture](docs/imgs/mdp-target.png)