import json
from dataclasses import replace
from decimal import Decimal
from pathlib import Path

import pytest

from secmaster.model import Subscription, Unresolvable
from secmaster.venues.coinbase import to_instrument

FIXTURES = Path(__file__).parent / "fixtures"


def product(name: str) -> dict:
    return json.loads((FIXTURES / f"{name}.json").read_text())


def subscription(product: dict) -> Subscription:
    return Subscription("coinbase", product["base_currency_id"], product["quote_currency_id"])


@pytest.mark.parametrize("name, scales, sizes", [
    ("btc_usd", (3, 9), (10, 10, 10)),
    ("doge_usd", (6, 2), (10, 10, 10)),
    ("shib_usd", (9, 1), (10, 10, 10)),
])
def test_products_map_to_instruments(name, scales, sizes):
    p = product(name)
    instrument = to_instrument(subscription(p), p)

    assert instrument.raw_symbol == p["product_id"]
    assert instrument.asset_class == "crypto"
    assert (instrument.price_scale, instrument.size_scale) == scales
    assert (instrument.tick_size, instrument.lot_size, instrument.min_order_size) == sizes


@pytest.mark.parametrize("name", ["btc_usd", "doge_usd", "shib_usd"])
def test_stored_values_convert_back_to_coinbase_decimals(name):
    p = product(name)
    instrument = to_instrument(subscription(p), p)

    def back(units: int, scale: int) -> Decimal:
        return Decimal(units).scaleb(-scale)

    assert back(instrument.tick_size, instrument.price_scale) == Decimal(p["price_increment"])
    assert back(instrument.lot_size, instrument.size_scale) == Decimal(p["base_increment"])
    assert back(instrument.min_order_size, instrument.size_scale) == Decimal(p["base_min_size"])


def test_a_different_pair_is_unresolvable():
    p = product("btc_usd")
    with pytest.raises(Unresolvable):
        to_instrument(replace(subscription(p), base_asset="XBT"), p)


@pytest.mark.parametrize("field, value", [
    ("trading_disabled", True),
    ("status", "delisted"),
    ("product_type", "FUTURE"),
])
def test_an_untradable_product_is_unresolvable(field, value):
    p = product("btc_usd") | {field: value}
    with pytest.raises(Unresolvable):
        to_instrument(subscription(p), p)
