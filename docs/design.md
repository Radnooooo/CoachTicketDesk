# Technical notes

## Scope

The supplied specification describes a ticket desk for a daily coach timetable. The [V1 roadmap](https://chatgpt.com/s/t_6b1caf47224c8191ba525d912429e210) adds a Qt desktop interface for macOS and Windows, multi-stop inventory, automatic seat allocation and transfers. The sample network follows the Scottish journey examples. No connection to a real transport operator is implied.

## Data and time

Stations have unique names. Routes have unique codes and 2–30 ordered stops. Each stop holds arrival and departure minutes relative to the first departure and the cumulative fare in pence. Times and fares must increase along a journey. Services refer to routes and store a start, capacity and unique number per operating date. Repeated numbers on different dates are separate services.

The application models one local timetable in civil minutes and does not convert time zones or disambiguate daylight saving transitions. A ticket closes at its boarding stop's departure minute. A coach may still accept travellers at later stops. A through booking becomes non-refundable when its first leg departs. Times beyond midnight retain their dates. Timetable changes on a service with order history are restricted to safe capacity changes. Station renames cascade to routes.

## Seat allocation

A leg from stop i to stop j occupies segments [i, j). The same seat can be used again at stop j. A passenger needs one seat free across the entire leg. Per-segment totals alone cannot prove this. No one changes seats during a leg. The booked figure on the service table is the maximum occupied seat count on any segment.

| Method | Ranking rule |
| --- | --- |
| First fit | Lowest seat number |
| Best fit | Fewest unused segments in the free run surrounding the request |
| Reduce fragmentation | Fewest remaining nonempty pieces, then best fit, then seat number |

The allocator finds the nearest occupied intervals around the requested range. The third rule is a heuristic. A lower local score does not guarantee more sales on every workload.

## Search and transactions

The planner matches boarding stations and groups possible second legs by transfer station. It accepts direct journeys or one change of 20–180 minutes with enough continuous seats on both coaches. Journey sorting uses arrival, total price or change count as the primary key. A full direct coach has a separate waiting list. A party of 1–8 is accepted only in full.

A command modifies a candidate state. Validation checks references, stop bounds, group sizes and uniqueness of every confirmed service/segment/seat tuple. The store saves the candidate before the desk replaces its live state. A refund releases the whole order. Waiting requests are scanned in ID order and assigned only when the whole party fits, skipping expired or infeasible requests. Large groups can wait longer under this policy. There are no networked concurrent sales.

## Persistence and recovery

The authoritative snapshot is UTF-8 JSON in `data/desk.json` under the operating system's per-user application data directory. A Qt lock prevents two writers. A validated prior snapshot is copied to `previous.json`. QSaveFile commits replacements atomically. If loading fails, recovery requires confirmation and preserves a damaged primary file before replacing it. The backup can be one transaction behind. The read-only projections `shifts.csv` and `waitlist.csv` are regenerated on save and load. An export failure produces a warning without reversing an already committed JSON transaction. Do not edit the CSVs as inputs.

Passenger and operations views are local workflows, not authorization boundaries. The application has no user accounts and stores no passwords. Passenger names and trip details are readable to the operating system account. Do not enter sensitive personal information.
