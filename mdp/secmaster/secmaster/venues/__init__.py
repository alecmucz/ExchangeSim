from secmaster.model import Instrument, Subscription, Unresolvable
from secmaster.venues import coinbase

VENUES = {"coinbase": coinbase.resolve}

def resolve(sub: Subscription) -> Instrument:
    if sub.venue not in VENUES:
        raise Unresolvable(f"no adapter for venue {sub.venue!r}")
    return VENUES[sub.venue](sub)
