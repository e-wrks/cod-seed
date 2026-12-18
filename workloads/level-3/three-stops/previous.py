"""Replay b669a29's inferred two-layer cases on the three-stop compiler."""
from suite import reproduce, v

v.tools={'fixed':v.tools['trial']}
reproduce(v.jobs())
