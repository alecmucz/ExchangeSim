# ExchangeSim

ExchangeSim is an exchange simulator built around a live market data pipeline. The end goal is a paper-trading venue for crypto and equities.

Right now it ingests Coinbase spot trades. A Python loader pulls instrument definitions from Coinbase's products API, and a C++26 feed handler streams trades over WebSocket, converts prices and sizes to fixed-point integers and writes them to TimescaleDB.

## Architecture

```mermaid
%%{init: {"flowchart": {"wrappingWidth": 400}}}%%
flowchart TB
    trader["<b>Trader</b><br/>[Person]<br/>Funds a simulated account, places<br/>paper trades, tracks a portfolio"]
    coinbase["<b>Coinbase Advanced Trade</b><br/>[External System]<br/>WebSocket trade feed, REST products API"]

    subgraph es["ExchangeSim [Software System]"]
        web["<b>Web App</b><br/>[Container: React, TypeScript]<br/>Accounts, orders and portfolio"]
        api["<b>API Application</b><br/>[Container: Java, Spring Boot]<br/>Order intake, paper fills at the<br/>latest price, ledger postings"]
        engine["<b>Matching Engine</b><br/>[Container: C++]<br/>In-memory order book"]
        loader["<b>Secmaster Loader</b><br/>[Container: Python, runs once]<br/>Turns subscriptions into instruments<br/>with price and size scales"]
        fh["<b>Feed Handler</b><br/>[Container: C++26]<br/>Decodes trades to fixed-point,<br/>writes each frame in one transaction"]
        ledger[("<b>Ledger DB</b><br/>[PostgreSQL]<br/>Accounts, orders, fills, positions")]
        mdb[("<b>Market Data DB</b><br/>[PostgreSQL + TimescaleDB]<br/>Subscriptions, instruments,<br/>trades hypertable")]
    end

    trader -. "Uses [HTTPS]" .-> web
    web -. "API calls [JSON/HTTPS]" .-> api
    api -. "Submits orders" .-> engine
    api -. "Reads and writes [JDBC]" .-> ledger
    api -. "Reads latest prices [JDBC]" .-> mdb
    coinbase -- "Product metadata [HTTPS]" --> loader
    coinbase -- "Trades [WebSocket]" --> fh
    loader -- "Reads subscriptions,<br/>writes instruments" --> mdb
    fh -- "Reads instruments,<br/>writes trades" --> mdb

    classDef person fill:#6fa8f7,stroke:#1f4e9c,color:#000
    classDef built fill:#cdd3da,stroke:#333,color:#000
    classDef builtdb fill:#cfe0f7,stroke:#333,color:#000
    classDef planned fill:#f2f2f2,stroke:#888,stroke-dasharray:5 5,color:#555
    classDef external fill:#8a9099,stroke:#333,color:#000
    class trader person
    class loader,fh built
    class mdb builtdb
    class web,api,engine,ledger planned
    class coinbase external
    style es fill:#ffffff,stroke:#555,stroke-dasharray:6 4
```

Dashed boxes are planned.

| Directory | Contents | Status |
|---|---|---|
| [`mdp/`](mdp/README.md) | Market data platform: C++ feed handler, Python loader | Working for Coinbase trades |
| `schemas/postgres/` | Database init SQL | Market data done, ledger empty |
| `backend/` | Spring Boot API | Skeleton |
| `frontend/`, `engine/` | Web app, matching engine | Not started |

## Run it

You need Docker with Compose.

```sh
cp .env.example .env   # set POSTGRES_USER and POSTGRES_PASS
docker compose up -d --wait db
```

Subscribe to a few pairs, then start ingestion. The loader resolves the pairs against Coinbase and exits, and the feed handler starts after it.

```sh
docker compose exec -T db sh -c 'psql -U "$POSTGRES_USER" -d exchangesim_marketdata' <<'SQL'
INSERT INTO subscriptions (venue, base_asset) VALUES ('coinbase', 'BTC'), ('coinbase', 'ETH')
ON CONFLICT DO NOTHING;
SQL

docker compose up -d --build
```

If no pair resolved, the feed handler exits and `docker compose logs secmaster-loader` says why.

Check what's landing:

```sh
docker compose exec db sh -c \
  'psql -U "$POSTGRES_USER" -d exchangesim_marketdata \
    -c "SELECT * FROM trades_decimal ORDER BY time DESC LIMIT 10;"'
```

A sample from my run, picked to show both sides:

```console
exchangesim_marketdata=# SELECT * FROM trades_decimal WHERE time <= '2026-12-16 01:18:10.6+00' ORDER BY time DESC LIMIT 10;
             time              | symbol  |  trade_id  |  price   |    size    | side
-------------------------------+---------+------------+----------+------------+------
 2026-12-16 01:18:10.585282+00 | BTC-USD | 1188243929 | 44455.68 | 0.00022696 | buy
 2026-12-16 01:18:10.585282+00 | BTC-USD | 1188243927 | 44455.06 |   0.000958 | buy
 2026-12-16 01:18:10.585282+00 | BTC-USD | 1188243928 | 44455.06 | 0.00022696 | buy
 2026-12-16 01:18:10.585282+00 | BTC-USD | 1188243926 | 44455.06 | 0.00003888 | buy
 2026-12-16 01:18:10.585282+00 | BTC-USD | 1188243930 | 44455.95 | 0.00022696 | buy
 2026-12-16 01:18:10.585282+00 | BTC-USD | 1188243931 | 44456.57 | 0.00022696 | buy
 2026-12-16 01:18:10.585282+00 | BTC-USD | 1188243932 | 44457.08 | 0.00018696 | buy
 2026-12-16 01:18:10.507895+00 | BTC-USD | 1188243925 | 44455.05 | 0.00000004 | sell
 2026-12-16 01:18:10.500828+00 | BTC-USD | 1188243924 | 44455.05 | 0.00000004 | sell
 2026-12-16 01:18:10.499261+00 | BTC-USD | 1188243923 | 44455.05 |  0.0000003 | sell
(10 rows)
```

The feed handler only reads instruments at startup, so after adding a subscription:

```sh
docker compose run --rm secmaster-loader
docker compose restart feedhandler
```

## Status

- About 995k BTC-USD and ETC-USD trades stored on my homelab VM between December 9 and 16, 2026, across at least 8 feed handler runs. No duplicates.
- Decode to commit: p50 1.6 ms, p99 4.1 ms over 229k frames. See [mdp/README.md](mdp/README.md#performance) for what that covers.
- The loader has unit tests. The C++ side has none yet, and there's no CI.

## Roadmap

- Parser and replay tests, with CI on GitHub Actions
- `MarketFeed`, a template that runs any venue's feed (in progress)
- A tickerplant that takes trades from every feed handler and writes them in batches
- Databento US equities as a second venue
- Gap detection and backfill, Grafana dashboards, a 7-day unattended run