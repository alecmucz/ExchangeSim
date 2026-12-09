\connect exchangesim_marketdata
CREATE EXTENSION IF NOT EXISTS timescaledb;

CREATE TYPE instrument_status AS ENUM ('active', 'inactive', 'deprecated');
CREATE TYPE asset_class AS ENUM ('crypto', 'stock');
CREATE TYPE side as ENUM ('buy','sell','unknown');

-- SecMaster Tables ----------------------------------------------------------------
CREATE TABLE subscriptions (
    venue       TEXT        NOT NULL,
    base_asset  TEXT        NOT NULL,
    quote_asset TEXT        NOT NULL DEFAULT 'USD',
    enabled     BOOLEAN     NOT NULL DEFAULT true,
    ts_added    TIMESTAMPTZ NOT NULL DEFAULT now(),

    CONSTRAINT pk_subscriptions PRIMARY KEY (venue, base_asset, quote_asset)
);

CREATE TABLE instruments (
    instrument_id  INTEGER GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    venue          TEXT              NOT NULL,
    raw_symbol     TEXT              NOT NULL,
    asset_class    asset_class       NOT NULL,
    base_asset     TEXT              NOT NULL,
    quote_asset    TEXT              NOT NULL,
    price_scale    SMALLINT          NOT NULL CHECK (price_scale BETWEEN 0 AND 18),
    size_scale     SMALLINT          NOT NULL CHECK (size_scale BETWEEN 0 AND 18),
    tick_size      BIGINT            NOT NULL CHECK (tick_size > 0),
    lot_size       BIGINT            NOT NULL CHECK (lot_size > 0),
    min_order_size BIGINT            NOT NULL CHECK (min_order_size > 0),
    status         instrument_status NOT NULL DEFAULT 'active',
    ts_updated     TIMESTAMPTZ       NOT NULL DEFAULT now(),

    CONSTRAINT uq_instruments_venue_raw_symbol UNIQUE (venue, raw_symbol),
    CONSTRAINT uq_instruments_venue_pair UNIQUE (venue, base_asset, quote_asset)
);

-- Trades Hypertable ---------------------------------------------------------------
CREATE TABLE trades
(
    ts_event      BIGINT   NOT NULL,
    ts_recv       BIGINT   NOT NULL,
    instrument_id INTEGER  NOT NULL,
    trade_id      BIGINT   NOT NULL,
    price         BIGINT   NOT NULL CHECK (price > 0),
    size          BIGINT   NOT NULL CHECK (size > 0),
    side          side     NOT NULL DEFAULT 'unknown',

    CONSTRAINT fk_trades_instrument FOREIGN KEY (instrument_id) REFERENCES instruments (instrument_id),
    CONSTRAINT uq_trades_instrument_trade UNIQUE (instrument_id, trade_id, ts_event)
);

SELECT create_hypertable('trades', by_range('ts_event', 86400000000000));

CREATE VIEW trades_decimal AS
SELECT to_timestamp(t.ts_event / 1e9)                      AS time,
       i.raw_symbol                                        AS symbol,
       t.trade_id,
       trim_scale(t.price / 10::numeric ^ i.price_scale)   AS price,
       trim_scale(t.size  / 10::numeric ^ i.size_scale)    AS size,
       t.side
FROM trades t
         JOIN instruments i USING (instrument_id);
