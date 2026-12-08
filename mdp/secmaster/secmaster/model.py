from dataclasses import dataclass
from decimal import Decimal

HEADROOM = 1


class Unresolvable(Exception):
    """This subscription can't become an instrument row right now."""


@dataclass(frozen=True, slots=True)
class Subscription:
    venue: str
    base_asset: str
    quote_asset: str

    def __str__(self) -> str:
        return f"{self.venue} {self.base_asset}-{self.quote_asset}"


@dataclass(frozen=True, slots=True)
class Instrument:
    venue: str
    raw_symbol: str
    asset_class: str
    base_asset: str
    quote_asset: str
    price_scale: int
    size_scale: int
    tick_size: int
    lot_size: int
    min_order_size: int

    @classmethod
    def from_increments(cls, sub: Subscription, *, raw_symbol: str, asset_class: str,
                        price_increment: str, size_increment: str, min_size: str) -> "Instrument":
        price_scale = scale_of(price_increment) + HEADROOM
        size_scale = scale_of(size_increment) + HEADROOM
        return cls(
            venue=sub.venue,
            raw_symbol=raw_symbol,
            asset_class=asset_class,
            base_asset=sub.base_asset,
            quote_asset=sub.quote_asset,
            price_scale=price_scale,
            size_scale=size_scale,
            tick_size=to_units(price_increment, price_scale),
            lot_size=to_units(size_increment, size_scale),
            min_order_size=to_units(min_size, size_scale),
        )

    def __str__(self) -> str:
        return (f"{self.venue} {self.raw_symbol}  "
                f"price_scale={self.price_scale} size_scale={self.size_scale}")


def scale_of(increment: str) -> int:
    exponent = Decimal(increment).normalize().as_tuple().exponent
    return max(0, -exponent)


def to_units(value: str, scale: int) -> int:
    shifted = Decimal(value).scaleb(scale)
    if shifted != shifted.to_integral_value():
        raise Unresolvable(f"{value} has more than {scale} decimals")
    return int(shifted)
