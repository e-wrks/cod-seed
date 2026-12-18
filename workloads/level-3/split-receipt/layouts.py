"""Vary owner coincidence while preserving distinct targets and one selected scorer."""
from itertools import product

from inputs import bp, layout, verify
from controls import combined

tool = bp.work/'final/build/bin/cod-booter'
verify('four owner positions', (
    (tool, ''.join(owners), layout(owners), combined)
    for owners in product('gn',repeat=4)
))
