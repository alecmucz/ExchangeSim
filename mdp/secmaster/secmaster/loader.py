import logging
import os
import sys
from collections import Counter

import psycopg

from secmaster import database, venues
from secmaster.model import Unresolvable

log = logging.getLogger("secmaster")


def main() -> int:
    logging.basicConfig(level=logging.INFO, format="%(message)s")
    outcomes = Counter(loaded=0, existed=0, skipped=0)

    with psycopg.connect(os.environ["MARKETDATA_DSN"], autocommit=True) as conn:
        pending = database.pending_subscriptions(conn)
        log.info("%d pending", len(pending))

        for sub in pending:
            try:
                instrument = venues.resolve(sub)
            except Unresolvable as reason:
                log.warning("skipped  %s: %s", sub, reason)
                outcomes["skipped"] += 1
                continue

            if database.insert_instrument(conn, instrument):
                log.info("loaded   %s", instrument)
                outcomes["loaded"] += 1
            else:
                log.info("existed  %s", instrument)
                outcomes["existed"] += 1

    log.info("done: %(loaded)d loaded, %(existed)d existed, %(skipped)d skipped", outcomes)
    return 0


if __name__ == "__main__":
    sys.exit(main())
