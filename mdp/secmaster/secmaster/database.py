from dataclasses import asdict

from psycopg import Connection
from psycopg.rows import class_row

from secmaster.model import Instrument, Subscription

PENDING = """
    SELECT s.venue, s.base_asset, s.quote_asset
    FROM subscriptions s
    LEFT JOIN instruments i USING (venue, base_asset, quote_asset)
    WHERE s.enabled AND i.instrument_id IS NULL
    ORDER BY s.venue, s.base_asset, s.quote_asset
"""

INSERT = """
    INSERT INTO instruments (venue, raw_symbol, asset_class, base_asset, quote_asset,
                             price_scale, size_scale, tick_size, lot_size, min_order_size)
    VALUES (%(venue)s, %(raw_symbol)s, %(asset_class)s, %(base_asset)s, %(quote_asset)s,
            %(price_scale)s, %(size_scale)s, %(tick_size)s, %(lot_size)s, %(min_order_size)s)
    ON CONFLICT DO NOTHING
"""


def pending_subscriptions(conn: Connection) -> list[Subscription]:
    with conn.cursor(row_factory=class_row(Subscription)) as cur:
        return cur.execute(PENDING).fetchall()


def insert_instrument(conn: Connection, instrument: Instrument) -> bool:
    return conn.execute(INSERT, asdict(instrument)).rowcount == 1
