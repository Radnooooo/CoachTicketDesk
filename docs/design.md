# Design and operating rules

The station has one local clock and one writer. It must sell only continuous seats on future departures, keep boarding passes traceable and recover from a failed change. The same C++17 model serves the console and Qt. Prices, receipts and refunds simulate transactions.

![Architecture of both clients and the shared booking model](../figures/system-architecture.png)

[Editable architecture](../figures/system-architecture.md) · [Mermaid source](../figures/system-architecture.mmd)

## Modules and interfaces

| Responsibility | Files | Inputs and outputs |
|---|---|---|
| Console | `cli/main.cpp`, `cli/storage.cpp`, `cli/digest.cpp` | Read one line at a time, parse bounded numbers and dates, authenticate a role and submit commands. Print fares, passes and rejection messages. |
| Desktop navigation and station access | `app/main.cpp`, `session.cpp`, `window.cpp`, `accounts.cpp` | Open local data or a temporary exercise, log in and expose the permitted pages. Qt owns child widgets through parent relationships. |
| Customer and agent screens | `app/search.cpp`, `booking.cpp`, `receipt.cpp`, `orders.cpp`, `replan.cpp`, `gate.cpp` | Convert form values to a query, itinerary, riders and requested seats. Show the ticket, its history and valid follow-up actions. |
| Station operations | `app/counter.cpp`, `operations.cpp`, `dashboard.cpp` | Select services, show the affected orders, preview schedule changes and inspect utilisation or transactions. |
| Drawing and export | `app/widgets.cpp`, `graphics.cpp`, `ticket.cpp`, `qr.cpp` | Render accessible controls and local ticket identifiers. PDF output is one page per usable rider and leg. |
| Core model | `include/desk.hpp`, `src/model.cpp`, `desk.cpp`, `sales.cpp` | Validate a State, obtain an order ID from hold, record issue or refund, and resolve a pass to its service, rider and leg. All commands recheck the session. |
| Planning | `src/planner.cpp`, `groups.cpp`, `schedule.cpp`, `disruptions.cpp` | Map stops, dates, party size and service changes to journeys, seat assignments, conflicts and replacement choices. |
| Reporting | `include/analytics.hpp`, `src/analytics.cpp` | Aggregate service loads, active fares, missed boardings and operator totals from orders and signed ledger events. |
| Persistence | `src/json.cpp`, `snapshot.cpp`, `calendar.cpp`, `app/storage.cpp`, `cli/storage.cpp` | Decode UTF-8 JSON, migrate legacy records, check references, commit a complete station file and project CSV views. |

### Main calls

1. `search(state, query, now)` returns bookable journeys and separate direct standby results. `available` checks seats across a whole leg. `recommendSeats` proposes concrete seats before checkout.
2. `Desk::hold` receives an itinerary, travellers and local time. `holdReturn` validates both directions before returning the outward order ID. `settle` issues every pass in the reservation. A hold ends at the earlier of five minutes and first boarding.
3. `Desk::checkIn(service, code, now)` returns the matched booking, leg and rider. The code must belong to the selected departure and be unused. Corrections go through `undoCheckIn` and create a separate event.
4. `refundRiders` accepts original passenger indices. `refund` accepts the entire remaining group. Both return any promoted order IDs. `rebook` takes a replacement trip and returns a new reference. The old reference is kept for history.
5. `Desk::commit` validates a candidate copy, calls its injected save function, then publishes the copy. A failed validation or failed primary write leaves the prior state intact. Persist IDs across calls because references to orders can expire on commit.

![Ticket sales, use and after-sales actions](../figures/ticket-lifecycle.png)

[Editable ticket lifecycle](../figures/ticket-lifecycle.md) · [Mermaid source](../figures/ticket-lifecycle.mmd)

## Time, fares and seat allocation

Times are civil minutes since 1970-01-01 on one timetable. Stop offsets support journeys crossing midnight. The system does not convert time zones or disambiguate daylight-saving changes. A service number is unique on its scheduled operating date. The timetable uses the current expected departure. At the exact departure minute the sale and voluntary refund windows are closed. An intermediate stop may still be open for a later boarding. Cancelled services never depart and retain the involuntary refund route.

For a leg from stop i to j, the occupied sections form the half-open interval [i, j). Seat 4 can be sold for A–B and then for B–C. A sale A–C needs the same physical seat free throughout. The timetable shows the largest confirmed load on one section. Occupancy includes temporary holds. These peaks may occur on different sections. The through-seat count checks the entire itinerary.

The planner groups second legs by transfer station. Direct travel and one change of 20–180 minutes are supported. Sort keys include arrival, total fare and number of changes. Each transaction covers the full group of 1–8. Waiting requests are scanned by increasing order ID. A group that cannot fit is skipped until it fits. This can make larger groups wait longer. Queue rank counts older, unexpired requests on overlapping sections. A seat release, capacity increase or suitable service change re-evaluates eligibility.

The full adult fare is the difference between cumulative stop fares. Student and child tickets pay 80% and 50% respectively, rounded half up for each traveller and coach in integer pence. A refund uses the original fare category. An exchange records the new total minus the remaining original fare. An owner name is distinct from a displayed traveller name.

## Changes after issue

- The pass index is the leg index times the original party size plus the rider index. Partial refunds mark original slots as refunded. Surviving names, seats and printed codes retain their positions. Whole refunds exclude previously refunded fares.
- Boarding opens 60 minutes before that rider's stop. A transfer requires a checked first coach that has arrived. Check-in is rejected for a wrong service, a withdrawn or replaced pass, a duplicate scan or an invalid connection. Staff may reverse an erroneous scan before departure if no later leg has been checked.
- A linked return requires reversed endpoints and a return after arrival. Its two holds settle, release or expire together. The confirmed directions remain linked but can be changed independently, subject to chronology. A return uses available seats in both directions. Standby is available for direct one-way services.
- Voluntary exchanges need the same endpoints and an unused future ticket. A temporary inventory view frees the old seats while searching, so a full first coach can be reused. Confirming revalidates all legs and issues a fresh ticket. Cancellation is blocked for affected confirmed trips already under way or checked in.
- The scheduled time stays fixed. The current shift delay determines expected times. Each leg retains its delay at purchase so timetable changes do not make historical sales unreadable. A gap under 20 minutes flags the connection. The system withholds unusable second-leg codes and can replace just that coach, preserving earlier seats and actual boarding times. Unsuitable unpaid holds release together.
- Ticket state after departure is calculated from times and per-rider check-ins. A wholly missed trip, a partly used trip and a completed trip remain visible. Ordinary past departures cannot be refunded. Previously exported PDFs are static. Only the live local register can authorise boarding.

## Storage contract

| File | Meaning |
|---|---|
| `desk.json` | Authoritative schema 7. Stations, ordered routes with stop offsets, shifts, orders and history. Read support for schemas 1–7. No fabricated cash history for imported tickets. |
| `previous.json` | Previously validated station snapshot after a subsequent successful save. A recovery may lose the latest transaction. Recovery preserves a damaged primary file separately. |
| `accounts.json` | Account ID, role, enabled flag, salt, derived key and password reset log. Manager-only recovery checks that passenger owners exist. Business backups omit credentials. |
| `shifts.csv` | Read-only view of schedule, endpoints, duration, capacity, booked peak, cancellation, delay, expected time and occupied peak. |
| `waitlist.csv` | Waiting records with order ID, service, passenger, stops and party. Expired requests keep their history but cannot be promoted. |

Schemas 2–4 introduced cancellation, ownership and per-traveller tickets. Schema 5 added refunds by rider. Schema 6 added reciprocal return links. Schema 7 distinguishes a recorded delay from the current estimate. Keep backups when moving forward. Older binaries cannot read newer files.

The Qt writer uses QSaveFile. The console stages data beside the target before replacement with std::filesystem. Both take exclusive locks and reject a concurrently opened station. A failed CSV refresh reports a warning and can be repeated from JSON. The CSVs are derived views. Editing a CSV does not update the register. A forced console exit may leave an empty `console.lock` directory. Verify that no writer is running before removing it.

The desktop uses QPasswordDigestor and the console implements the same PBKDF2-HMAC-SHA256 format with 600,000 iterations, a random 16-byte salt and a 32-byte key. The handoff test authenticates a desktop account via the CLI. Password reset preserves the account's enabled flag. Filesystem access by the local operator is trusted. Qt Network is used for local key derivation. There is no network service.

## Measurement and limitations

Confirmed fares are assigned to the scheduled date of each coach. Occupancy divides paid seat-sections by offered seat-sections. The no-show denominator counts active rider-legs whose boarding time has passed. The activity ledger follows the time of each transaction. Outflows include both refunds and negative exchange differences. A balance for an individual day can differ from the value of that day's services.

For group seating, the four-seat row consists of two pairs separated by an aisle. At most 16 subsets per row are considered. The best partial plan for each group size favours fewer rows, intact adjacent pairs, then preference rank. On a fragmented vehicle, adjacency is not guaranteed.

Run `coach_compare` from either build directory. The fixed seed 7719 generates 50 services, each with 12 seats, 8 sections and 55 single-rider requests. No refunds or queues are included. A long trip covers at least four sections. GCC and MSVC returned the same counts.

| Rule | Accepted / 2,750 | Long trips / 799 | Seat-sections / 4,800 |
|---|---:|---:|---:|
| First free seat number | 1,666 | 374 | 3,991 |
| Smallest free run that fits | 1,668 | 372 | 4,003 |
| Fewest residual pieces, then best fit | 1,668 | 372 | 4,003 |

The latter two rules sold two additional tickets overall and accepted two fewer long trips. One synthetic workload cannot establish a universally better policy. A full-state copy and validation simplify rollback for a single local station. Larger deployments would require separate performance and concurrency testing.

## References and provenance

The shared model builds on the [v6.0.1 desktop implementation](https://github.com/Radnooooo/CoachTicketDesk/tree/2ef9ce19515d6914851c75f1b13c2a95daed70cd). The retained QR renderer encodes only a local ticket reference using Version 1-L, the alphanumeric mode and mask zero.

Implementation references retained from the original project include the [Qt PBKDF2 API](https://doc.qt.io/qt-6/qpassworddigestor.html), [OWASP password storage guidance](https://cheatsheetseries.owasp.org/cheatsheets/Password_Storage_Cheat_Sheet.html), QR [block dimensions](https://www.thonky.com/qr-code-tutorial/error-correction-table), [format bits](https://www.thonky.com/qr-code-tutorial/format-version-tables) and [module placement](https://www.thonky.com/qr-code-tutorial/module-placement-matrix).
