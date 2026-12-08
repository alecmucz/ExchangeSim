import pytest

from secmaster.model import Unresolvable, scale_of, to_units


@pytest.mark.parametrize("increment, scale", [
    ("0.01", 2),
    ("0.00000001", 8),
    ("1", 0),
    ("0.010", 2),
    ("10", 0),
])
def test_scale_is_the_number_of_decimals(increment, scale):
    assert scale_of(increment) == scale


@pytest.mark.parametrize("value, scale, units", [
    ("0.01", 2, 1),
    ("0.01", 3, 10),
    ("0.1", 1, 1),
    ("1", 0, 1),
    ("59373.57", 2, 5937357),
])
def test_units_shift_the_decimal_point(value, scale, units):
    assert to_units(value, scale) == units


def test_units_refuse_to_round():
    with pytest.raises(Unresolvable):
        to_units("0.001", 2)
