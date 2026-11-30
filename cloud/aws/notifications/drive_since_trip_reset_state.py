"""Trip-counter reset detection for the independent dashboard period."""

from dataclasses import dataclass, replace
from typing import Optional

RESET_MIN_DROP_KM = 0.5


@dataclass(frozen=True)
class TripResetState:
    latest_trip_km: Optional[float] = None
    latest_at: int = 0
    reference_trip_km: Optional[float] = None
    reference_at: int = 0
    reset_count: int = 0


def apply(state: TripResetState, value, received_at: int):
    if (isinstance(value, bool) or not isinstance(value, (int, float))
            or not 0 <= value <= 2000 or received_at <= state.latest_at):
        return state
    current = float(value)
    reset = (state.latest_trip_km is not None
             and current <= state.latest_trip_km - RESET_MIN_DROP_KM)
    return replace(
        state, latest_trip_km=current, latest_at=received_at,
        reference_trip_km=(current if reset else state.reference_trip_km),
        reference_at=(received_at if reset else state.reference_at),
        reset_count=(state.reset_count + 1 if reset else state.reset_count),
    )


def apply_backfill(state: TripResetState, samples):
    """Apply chronological offline samples without letting replay rewind live state."""
    valid = sorted(
        (
            (int(sampled_at), float(value))
            for sampled_at, value in samples
            if (not isinstance(sampled_at, bool)
                and isinstance(sampled_at, int)
                and sampled_at > 0
                and not isinstance(value, bool)
                and isinstance(value, (int, float))
                and 0 <= float(value) <= 2000)
        ),
        key=lambda sample: sample[0],
    )
    if not valid:
        return state

    previous = (
        (state.latest_at, state.latest_trip_km)
        if state.latest_trip_km is not None and state.latest_at < valid[0][0]
        else None
    )
    resets = []
    for sampled_at, current in valid:
        if previous and sampled_at > previous[0] and current <= previous[1] - RESET_MIN_DROP_KM:
            resets.append((sampled_at, current))
        if previous is None or sampled_at > previous[0]:
            previous = (sampled_at, current)

    new_resets = [sample for sample in resets if sample[0] > state.reference_at]
    latest_at = state.latest_at
    latest_trip_km = state.latest_trip_km
    if valid[-1][0] > latest_at:
        latest_at, latest_trip_km = valid[-1]
    if not new_resets:
        return replace(
            state, latest_at=latest_at, latest_trip_km=latest_trip_km,
        )
    reference_at, reference_trip_km = new_resets[-1]
    return replace(
        state,
        latest_at=latest_at,
        latest_trip_km=latest_trip_km,
        reference_at=reference_at,
        reference_trip_km=reference_trip_km,
        reset_count=state.reset_count + len(new_resets),
    )


def distance_km(state: TripResetState):
    if (state.reference_at <= 0 or state.reference_trip_km is None
            or state.latest_trip_km is None
            or state.latest_trip_km < state.reference_trip_km):
        return None
    return state.latest_trip_km - state.reference_trip_km
