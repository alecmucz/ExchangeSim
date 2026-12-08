import json
from urllib.error import HTTPError
from urllib.request import Request, urlopen

from secmaster.model import Instrument, Subscription, Unresolvable

API = "https://api.coinbase.com/api/v3/brokerage/market/products"
HEADERS = {"User-Agent": "exchangesim-secmaster"}
TIMEOUT_S = 10
NOT_LISTED = 404


def resolve(sub: Subscription) -> Instrument:
    raw_symbol = f"{sub.base_asset}-{sub.quote_asset}"
    return to_instrument(sub, fetch_product(raw_symbol))


def fetch_product(raw_symbol: str) -> dict:
    request = Request(f"{API}/{raw_symbol}", headers=HEADERS)
    try:
        with urlopen(request, timeout=TIMEOUT_S) as response:
            return json.load(response)
    except HTTPError as error:
        if error.code == NOT_LISTED:
            raise Unresolvable("not listed by coinbase") from error
        raise


def to_instrument(sub: Subscription, product: dict) -> Instrument:
    symbol = product["product_id"]
    pair = (product["base_currency_id"], product["quote_currency_id"])
    if pair != (sub.base_asset, sub.quote_asset):
        raise Unresolvable(f"coinbase lists {symbol} as {pair[0]}-{pair[1]}")
    if product["product_type"] != "SPOT":
        raise Unresolvable(f"{symbol} is {product['product_type']}, not SPOT")
    if product["status"] != "online" or product["trading_disabled"]:
        raise Unresolvable(f"{symbol} is not tradable")

    return Instrument.from_increments(
        sub,
        raw_symbol=symbol,
        asset_class="crypto",
        price_increment=product["price_increment"],
        size_increment=product["base_increment"],
        min_size=product["base_min_size"],
    )
