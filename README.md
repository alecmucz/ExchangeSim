# ExchangeSim

A simulated exchange. Users start with a custom USD balance and trade crypto pairs against live market data.

## MVP

Paper trading. Orders fill at the live market price, so there's no matching engine yet.

- Market feed handler that ingests one crypto feed into TimescaleDB
- Ledger database for user accounts, balances, orders and fills
- Spring Boot backend for placing orders and tracking positions
- React + TypeScript frontend for viewing prices, placing trades and seeing your portfolio
- Every pair is quoted in USD (`X/USD`)

## Later

- C++ in-memory matching engine (LMAX-style)
- Tickerplant and multiple feeds

## Layout

| Directory   | Contents                          |
|-------------|-----------------------------------|
| `backend/`  | Spring Boot API                   |
| `frontend/` | React app                         |
| `mdp/`      | Market Data Platform (C++ feed handler, Python secmaster) |
| `engine/`   | Matching Engine (C++) (not started)     |
| `schemas/`  | Postgres + Protobuf schemas       |

## Status

Early. Currently focused on market data ingestion.

## Run it

```sh
cp .env.example .env            # set POSTGRES_USER / POSTGRES_PASS
docker compose up -d --build    # db -> secmaster-loader -> feedhandler
docker compose exec db psql -U "$POSTGRES_USER" -d exchangesim_marketdata \
  -c 'SELECT * FROM trades_decimal ORDER BY time DESC LIMIT 10;'
```
