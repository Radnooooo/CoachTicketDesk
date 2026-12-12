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

## Group seats and reproducible comparison

The four-seat row is arranged as two pairs and an aisle. For a group, the planner considers up to 16 subsets of each row. It keeps the best partial plan per traveller count, preferring fewer rows, then more intact pairs, then a lower combined strategy rank. Adjacent seats cannot be promised if the vehicle is fragmented. Window and aisle modes stably move the requested seats to the front of the selected strategy's ranking. A preference is optional. The user can always inspect and change the selected seats before confirming.

Run `build/coach_compare` (Windows `build/Release/coach_compare.exe`) for an in-memory comparison. Seed 7719 drives 50 independent fictitious services with 12 seats, 8 segments and 55 single-rider requests each. Origin indices are sampled uniformly by remainder, followed by a downstream destination. Long journeys span at least four segments. No refunds or queues are included. The time covers the complete test loop including validation and copying. One Apple Silicon release run gave these results.

| Method | Sold / 2,750 | Long trips sold / 799 | Seat segments used / 4,800 | Elapsed ms |
| --- | ---: | ---: | ---: | ---: |
| First fit | 1,666 | 374 | 3,991 | 26.89 |
| Best fit | 1,668 | 372 | 4,003 | 17.65 |
| Reduce fragmentation | 1,668 | 372 | 4,003 | 17.62 |

Both run-aware methods sold two additional tickets and used twelve more seat segments, while accepting two fewer long trips. The matching totals do not imply equivalent algorithms. Timings vary by machine and run order. These synthetic results cannot establish a universal winner.

## Daily report

Boardings count each traveller once per coach. A connecting passenger boards twice. Revenue is the sum of the confirmed fare on each leg multiplied by party size, assigned to each service's start date. Utilization divides occupied seat segments by all offered seat segments, without weighting distance. Waitlist counts include only requests whose boarding time is still ahead. Queue position counts earlier active requests with overlapping segments on that coach. It is not a guarantee because the entire group must fit.

The capacity preview runs the normal schedule command against a private copy with a no-op save callback. The button to review the change opens a separate confirmation. The real command revalidates the service and processes the queue in a single save. The daily CSV contains service-level aggregates only.

## Disruptions and history

Cancelling a service is irreversible and blocked once the service or any affected confirmed journey has started. It closes all waiting requests for that service, marks affected confirmed tickets as disrupted, releases their seats on all legs and runs the normal promotion pass on remaining coaches. Cancelled services remain in historical views and are excluded from offered capacity. A disrupted ticket remains eligible for an involuntary refund after the original departure.

Replacement search starts on the later of the original travel date and today, covers two calendar days and ranks viable journeys by distance from the original boarding time, arrival, then fare. All passengers travel between the same endpoints. The total fare difference is informational. Confirmation rechecks each leg, prefers seats together, marks the old order as rebooked and creates a linked confirmed order in one commit. No money is transferred.

Schema 2 adds the cancellation flag, order states and the replacement reference. Schema 1 files and the bundled sample are read with safe defaults. New writes use schema 2. Older application versions do not support schema 2. Back up the data folder before switching versions.

The PDF writer uses the native Qt paint engine and a temporary save file. It checks the order status and boarding time at export. Exported files are static and cannot be revoked after a cancellation. The local booking record is authoritative.

## v5 access model

Accounts use the [Qt PBKDF2 implementation](https://doc.qt.io/qt-6/qpassworddigestor.html) with SHA-256, 600,000 iterations, 16 independent random salt bytes and a 32-byte result. See the [OWASP password storage guidance](https://cheatsheetseries.owasp.org/cheatsheets/Password_Storage_Cheat_Sheet.html). No passwords or account records are included in a station export. The application uses Qt Network only for local derivation and does not contact a server. A local OS user who can alter files remains trusted. The first manager must be provisioned by the device owner. Accounts are not deleted or recycled. Schema 3 records passenger ownership by immutable user ID. Older orders are staff-only and practice uses an isolated in-memory state. Manager-only commands check the role in the domain. The application is designed for a single local station process.

## v6 local tickets

Schema 4 stores traveller names, per-leg passes, hold deadlines and transaction history. Earlier grouped orders retain the lead name with guest labels for unnamed passengers and stable legacy ticket numbers. Past cash activity is never invented. A hold reserves the complete trip until the earlier of five civil minutes or first boarding. On expiry, release and standby promotion share a save. A crashed session can resume a still-current hold. Normal issue, refund, standby promotion and replacement create simulated ledger entries only. Adult fares use the full amount, student fares use 80% and child fares 50%. Rounding is half up per rider per coach in pence. There is no payment connection, real tender acceptance, remote notification or personal card field.

Each active passenger/leg pair has a unique locally looked-up boarding code. The matrix renderer uses QR Version 1-L alphanumeric mode, a fixed mask (zero), the [version 1 block dimensions](https://www.thonky.com/qr-code-tutorial/error-correction-table), [format bits](https://www.thonky.com/qr-code-tutorial/format-version-tables) and [module placement](https://www.thonky.com/qr-code-tutorial/module-placement-matrix). No external QR library is shipped. A USB scanner configured for keyboard input can supply the same text as manual entry. The scanner must be used against the issuing local register. PDFs are static, with one page per traveller per remaining leg. The register checks cancellation, service, duplicate scans, prior legs and the local 60-minute boarding window before accepting a pass. Confirmed tickets with check-ins are protected from refunds and disruptions.
