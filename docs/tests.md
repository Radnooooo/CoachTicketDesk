# Verification record · 6.3.0

[Build instructions](../README.md) · [Running demonstration](demo.mp4) · [Design](design.md) · [Sample data](../data/sample/README.md)

Windows x64 verification used CMake 4.4.3, GCC 16.2.0 with Ninja, MSVC 19.44.35211 and Qt 6.8.3. Console and domain tests run without Qt. Integrations use isolated directories or in-memory desks. Interface fixtures use an injected clock on 12 December 2026. The ordinary application uses the machine clock.

| Check | Outcome |
|---|---|
| GCC C++17 release, warnings treated as errors | 6 of 6 suites passed |
| MSVC C++17 release, Qt Widgets, warnings treated as errors | 10 of 10 suites passed, including the same 6 portable suites |
| MSVC AddressSanitizer with debug information | 10 of 10 suites passed with no reported memory errors |
| Cppcheck warning, performance and portability analysis | No diagnostics for src, cli, app or tests with missing include reports excluded |
| Local Windows package | Extracted GUI smoke test exited with 0. The extracted console found D01 with a system-only PATH. |

Counts below describe individual scenarios. CTest groups related checks into executables. These counts do not represent separate independent deployments.

## Acceptance cases

| ID | Input or action | Expected | Observed | Reproducible test |
|---|---|---|---|---|
| TC-01 | Look up C101 and attempt sale on a past service via the executable | Exact departure text and no mutation | “This shift has departed”, same SHA-256 of desk.json | [Console](../tests/console.cmake) |
| TC-02 | Register an invalid username or a short password. Reset a disabled agent and then enable it | Reject invalid accounts and old password, preserve disabled state | Disabled login rejected. Only the replacement worked after enabling. Reset log retained. Plaintext absent from account file | [Storage](../tests/storage.cpp) |
| TC-03 | Remove a referenced station, route or sold shift, then an unreferenced record | Reject referenced records, allow unused records after confirmation | All three unsafe removals rejected. Unused shift, route and station removed. GUI confirmed deletion of Z21 | [Lifecycle](../tests/lifecycle.cpp), [GUI](../tests/gui.cpp) |
| TC-04 | Generate weekdays over a week with one duplicate C201 | Reject whole batch. A new number creates five departures | One conflict reported. Snapshot unchanged. Five C202 departures accepted. Console duplicate also left the same file hash | [Lifecycle](../tests/lifecycle.cpp), [console](../tests/console.cmake) |
| TC-05 | Passenger and agent filter by terminal, C101 across dates and Dundee as a stop | Read-only results and accurate status | 4 terminal matches on the selected date, 9 C101 dates, 27 intermediate-stop matches. No edit or cancellation actions | [GUI](../tests/gui.cpp) |
| TC-06 | Three fare classes, two coaches, edit from review, reselect and issue | Release old hold, retain details, calculate per-leg fares, issue six passes | Three names and fare choices retained. GUI total £41.40. Six distinct QR codes. Separate odd-pence fixture also passed | [GUI](../tests/gui.cpp), [lifecycle](../tests/lifecycle.cpp) |
| TC-07 | Refund an unused companion while another rider is checked in | Keep valid tickets and promote an eligible waiting rider | One group promoted on first coach. Other seats retained. Checked passenger refund and duplicate requests rejected | [Lifecycle](../tests/lifecycle.cpp) |
| TC-08 | Reschedule the remaining party to a higher fare | Old order replaced, charge only the difference | New two-person reference with +821 pence. Old pass rejected. Full subsequent refunds balanced to zero | [Lifecycle](../tests/lifecycle.cpp) |
| TC-09 | Attempt boarding 61 and 59 minutes before departure, repeat and undo | Open within 60 minutes, block duplicate scans, log correction | First rejected, second accepted. Undo restored the expected state. Wrong service and late undo rejected | [Lifecycle](../tests/lifecycle.cpp), [GUI](../tests/gui.cpp) |
| TC-10 | Delay T14 by 25 minutes | Warn about a 10-minute transfer and offer a replacement | Warning displayed. Only T14 remained printable. N26 replacement preserved the first boarding. A separate unused ticket was refundable | [Lifecycle](../tests/lifecycle.cpp), [GUI](../tests/gui.cpp) |
| TC-11 | Reconcile seven days, verify cash and card, export logged activity | Counts, money and CSV cell escaping must agree with the records | £36.30 active fares, £14.02 returned, 2 missed of 3 due. Formula-like text escaped. No credentials or passenger names in ledger export | [Lifecycle](../tests/lifecycle.cpp), [storage](../tests/storage.cpp) |
| TC-12 | Break the main file. Preview an invalid then a valid manual backup | Keep damaged copy, roll back to validated data and require consent | One damaged file kept. Invalid restore rejected. Valid restore retained the previous live snapshot | [Storage](../tests/storage.cpp), [GUI](../tests/gui.cpp) |

## Additional boundaries and service cases

| Case | Input or action | Expected | Observed |
| --- | --- | --- | --- |
| 01 | Seat 1 on A–B, then B–C | Reuse allowed | Both orders confirmed |
| 02 | Sell seat 1 again on A–B | Reject overlap | Error, no extra sale |
| 03 | Request the same seat twice | Reject party | Duplicate rejected |
| 04 | Empty name or zero passengers | Reject | Both invalid inputs rejected |
| 05 | Reverse the stop indices | Reject | Invalid segment rejected |
| 06 | Buy and refund exactly at departure | Both closed | Both rejected |
| 07 | Browse a past service | Required English message | This shift has departed |
| 08 | Board at B after A has departed | Allow if B is still open | Booking confirmed |
| 09 | Join a queue when seats are free | Reject | Directed to book |
| 10 | Refund A–B while B–C is occupied | Through request must wait | Remained queued |
| 11 | Release a through seat | First eligible request wins | Only first promoted |
| 12 | Withdraw, then release another seat | No promotion | Withdrawn record retained |
| 13 | Connections with 19 and 20 minutes | Only 20 minutes qualifies | One valid connection |
| 14 | Sort direct and cheaper transfer | Price favours transfer | Fare of 700 pence ranked first |
| 15 | Sell out leg two after search | No partial sale | Zero occupancy on leg one |
| 16 | Refund a connecting ticket | Both legs released | Both counts zero |
| 17 | Same service number on same date | Reject | Duplicate error |
| 18 | Capacity 81, then shrink below a sold seat | Reject both | Both rejected |
| 19 | Increase capacity on full coach | Promote waiting group | Promotion flag persisted in state |
| 20 | Throw from save callback | Keep confirmed order | Refund rejected and state retained |
| 21 | Restart with Chinese names and changed date | Do not reseed | Names and original dates retained |
| 22 | Open a second writer | Reject | Lock held by first writer |
| 23 | Corrupt primary file and recover | Preserve damaged file and prior state | Both verified |
| 24 | Click two-coach seat tabs and choose seat 8 | Manual selection kept | P2 assigned seat 8 on the first leg |
| 25 | Use GUI to buy, refund, join, withdraw and promote | Correct final statuses | All transitions verified |
| 26 | Filter by service and terminal, add service, station and route | Filter counts and new records | 1 service, 4 terminal matches, three records added |
| 27 | Launch with --smoke | Visible desk window with New sale | Startup test exited successfully |
| 28 | Hold the last three seats | Show 0 sold and 3 occupied | All seats blocked, sales remained 0 until settlement |
| 29 | Wait exactly five minutes to settle | Expire the hold | Settlement refused, release occurred once |
| 30 | Create an impossible return or fail a paired write | Never create a single half | Snapshot unchanged and no one-sided ticket |
| 31 | Issue three travellers on a two-leg outward and a direct return | Produce nine passes | Six outward and three return codes |
| 32 | Change the return and reopen the data | Preserve the reciprocal link | Outward and new return pointed to each other |
| 33 | Refund the replacement return only | Leave outward journey usable | Outward remained confirmed at its original fare |
| 34 | Cancel a service underlying a held return | Release the whole pair | Neither held direction occupied a seat |
| 35 | Reduce T14's delay to 15 minutes | Exact 20-minute transfer is valid | Warning cleared |
| 36 | First coach has left, only one group member boarded | Only that member can present the new second pass | One usable replacement pass |
| 37 | Alter a saved sale, duplicate a code or replay an event | Reject malformed state | All 37 negative inputs rejected, including JSON, calendar and snapshot checks |
| 38 | Load a schema 4 sale | Preserve original IDs, passes and charges | Upgraded bytes matched the schema 7 reference |
| 39 | Sell in the CLI, scan in Qt, refund in the CLI and board a promoted traveller after midnight | One active seat per rider, no reused ticket code | Two boardings, no misses, £28.03 collected, £8.01 returned, £20.02 active |
| 40 | Build the practice desk at 23:47 | Check in tomorrow's D01 immediately | Two people in the manifest, first boarding recorded |
| 41 | Refund the student from a three-rider transfer | Retain the other four passes unchanged | Six PDF codes became four. Both student codes disappeared. £27 remained |
| 42 | Try to issue a hold after a persistence error | Keep the unissued hold and original seats | No passes created, retry succeeded |
| 43 | Resize search, seat map, bookings, gate, return search and review, delay alert and practice home | No horizontal scrolling of the whole page at 960 × 640 | All eight viewport assertions passed at three native scales |
| 44 | Revenue and inventory recomputation after mixed actions | No double-booked seat or unexplained penny | All 1,200 mutations and 120 reloads reconciled |
| 45 | Try a second writer, including across GUI and CLI | Exclusive station access | Both directions of lock contention were refused |

## Independent checks

- [Inventory](../tests/inventory.cpp) uses seed 157 and 12 independent 100-step runs. At each step it reconstructs six sections by 16 seats, evaluates all 21 contiguous intervals and compares against actual availability and seat suggestions. A separate fixed fare calculation matches both the ledger and the daily report. There were 272 immediate sales, 285 queue entries, 233 whole refunds, 81 withdrawals, 126 holds, 39 settlements, 48 releases and 116 partial refunds. Refunds triggered 91 promotions. These promotions are consequences of actions, excluded from the 1,200 total.
- [Cross-client handoff](../tests/handoff.cpp) creates two passenger accounts, an agent and a manager. It closes and reopens real station files between roles. The checked-in passenger keeps the original pass. The refunded passenger's old code fails. A second passenger cannot open the first passenger's booking.
- [Snapshots](../tests/snapshots.cpp) checks UTF-8, surrogate handling, duplicate keys, malformed JSON, invalid dates, inconsistent references, charges and duplicate ledger events. The domain's [core suite](../tests/core.cpp) also passed 67 explicit assertions.
- [Widget checks](../tests/gui.cpp) exercise live controls. For screenshots and PDF fixtures, run `gui_checks` with a writable output directory. On Windows use `.\build\Release\gui_checks.exe build/evidence` after adding the Qt bin directory to PATH. Native checks used 100%, 125% and 150% scaling. Screenshots use the 100% fixture.
- Six PDFs were rendered with Poppler at 116 dpi. An external ZXing-C++ decoder matched exactly one code per page against extracted text on all 21 pages. Direct, transfer, Unicode, mixed fares, partial refund and at-risk examples produced 2, 4, 4, 6, 4 and 1 pages. Codes were unique inside each document. These verification tools are separate from the built application.
- [Recording driver](../tests/demo.cpp) runs the Qt widgets against fixed sample data. Its 109.85-second recording shows service creation, lookup, a purchase, check-in, the unused companion refund, standby promotion, a delay and the ledger. The pointer and captions describe automated interactions. No personal desktop or live payment was recorded.

## Running cases

| Scenario | Evidence |
|---|---|
| Sign-in and entry points | [Login](images/login.png) · [Practice](images/practice.png) · [Ticket desk](images/today.png) |
| Search and schedule | [Passenger](images/passenger.png) · [Services](images/services.png) · [Results](images/journeys.png) · [Narrow layout](images/compact.png) |
| Checkout | [Seats](images/seats.png) · [P2 assignment](images/compact-seats.png) · [Review](images/review.png) · [Return](images/return-review.png) |
| Gate and after-sales | [Booking](images/booking.png) · [Small window](images/compact-booking.png) · [Check-in](images/gate.png) · [Partial refund](images/partial.png) · [Waiting](images/queue.png) |
| Exceptions and reports | [Cancellation](images/disrupted.png) · [Delay](images/risk.png) · [Replacement](images/rescue.png) · [Segment loads](images/segments.png) · [Period](images/range.png) · [Activity](images/history.png) |

The tests use local files, simulated fares and a keyboard-style ticket input. Physical scanners, external payment processors, macOS execution and a different physical PC were not tested in this verification run.

## Earlier release checks

The following results were recorded for earlier versions. The v6.0.1 macOS checks describe that release.

Run CTest from a clean build as described in the README. The core suite uses a fixed integer clock, the storage suite creates a temporary directory, and the widget tests use a fixed local date and in-memory desk. All examples below were run against the implementation. The last column describes the observed result.

| Case | Input or action | Expected | Observed |
| --- | --- | --- | --- |
| 01 | Seat 1 on A–B, then B–C | Reuse allowed | Both orders confirmed |
| 02 | Sell seat 1 again on A–B | Reject overlap | Error, no extra sale |
| 03 | Request the same seat twice | Reject party | Duplicate rejected |
| 04 | Empty name or zero passengers | Reject | Both invalid inputs rejected |
| 05 | Reverse the stop indices | Reject | Invalid segment rejected |
| 06 | Buy and refund exactly at departure | Both closed | Both rejected |
| 07 | Browse a past service | Required English message | This shift has departed |
| 08 | Board at B after A has departed | Allow if B is still open | Booking confirmed |
| 09 | Join a queue when seats are free | Reject | Directed to book |
| 10 | Refund A–B while B–C is occupied | Through request must wait | Remained queued |
| 11 | Release a through seat | First eligible request wins | Only first promoted |
| 12 | Withdraw, then release another seat | No promotion | Withdrawn record retained |
| 13 | Connections with 19 and 20 minutes | Only 20 minutes qualifies | One valid connection |
| 14 | Sort direct and cheaper transfer | Price favours transfer | Fare of 700 pence ranked first |
| 15 | Sell out leg two after search | No partial sale | Zero occupancy on leg one |
| 16 | Refund a connecting ticket | Both legs released | Both counts zero |
| 17 | Same service number on same date | Reject | Duplicate error |
| 18 | Capacity 81, then shrink below a sold seat | Reject both | Both rejected |
| 19 | Increase capacity on full coach | Promote waiting group | Promotion flag persisted in state |
| 20 | Throw from save callback | Keep confirmed order | Refund rejected and state retained |
| 21 | Restart with Chinese names and changed date | Do not reseed | Names and original dates retained |
| 22 | Open a second writer | Reject | Lock held by first writer |
| 23 | Corrupt primary file and recover | Preserve damaged file and prior state | Both verified |
| 24 | Click two-coach seat tabs and choose seat 8 | Manual selection kept | Seat 8 on first leg |
| 25 | Use GUI to buy, refund, join, withdraw and promote | Correct final statuses | All transitions verified |
| 26 | Filter by service and terminal, add service, station and route | Filter counts and new records | 1 service, 4 terminal matches, three records added |
| 27 | Launch with --smoke | Visible window with a bookable result | Startup test exited successfully |

Test source files cover multiple assertions per case. The table groups related checks. No live passenger data is used.

### v2 regression checks

The core suite passed 42 checks. With seats 1 and 4 occupied, an adjacent pair was expected at 5 and 6 and selected there. A window request returned 5 and 8. An aisle request returned 2 and 3. The four-person recommendation occupied a whole row. Seven free seats yielded seven selections and an eight-person request yielded none. In the GUI, moving one day forward and back preserved the route, the direct-only filter returned three options and choosing aisle seats checked 2 and 3. The 960 × 640 search view wrapped into two rows.

### v3 regression checks

For a two-seat service with a different occupied seat on each of two segments, the report correctly showed peak occupancy of 1, through availability of 0 and £9 in fares. After withdrawal, refund and automatic promotion, the confirmed fare was £13, three seat segments were occupied and no active groups remained. Empty dates produced 0% utilization. The sample report produced nine rows with no passenger names. The GUI also exercises navigation from a segment chart into the filtered service list.

Previewing five seats on X42 predicted one promotion and zero through seats. The stored capacity remained four and Sam was still waiting. Confirming a separate increase on C101 changed its real capacity from 32 to 35. The core suite passed 48 checks.

### v4 regression checks

The core suite passed 67 explicit checks including a blocked cancellation during a connection, repeated cancellation, an unavailable replacement, preserving endpoints, failed-save rollback and a later involuntary refund. The widget suite selected X20, confirmed the impact, replaced the five-person booking and verified the new reference. The PDF test verified direct and connecting exports and rejected an already refunded ticket. The long station name and Chinese passenger example was rendered with Poppler and inspected for clipping. An injected clock moved from 07:59 to 08:00. Checkout closed while retaining the unsaved passenger name. A service table left open updated its departure message.

The independent inventory test uses a seeded generator and a separate two-dimensional grid. After each of 1,200 actions it checks 21 possible intervals, group suggestions, occupancy, waiting eligibility and the report. There were 447 initial sales, 339 queued groups, 339 refunds and 75 withdrawals. Refunds triggered 122 automatic promotions. All checks passed.

A normal CTest run contains five test programs or modes. The desktop workflow uses Apple Clang and MSVC with warnings treated as errors. The GUI test uses Qt's offscreen platform with the real widgets. The deployment step extracts the ZIP and launches its window in smoke mode on the hosted runner. A hosted runner has build tools installed. End-user machines with no compiler or supporting runtimes were not independently tested.

### v5 regression checks

Five local test suites passed. An identically named passenger could not see or refund someone else's booking. The ticket agent could view the booking but could not change stations. A disabled account failed to sign in. After changing a passphrase only the new one worked. Registration, manager bootstrap protection, practice isolation, role navigation, split pair warnings, persistent date filters, booking lookup and timed departures were checked. The sign-in and desk windows were reviewed at desktop size, with search also at 960 × 640.

### v6 regression checks

Six local suites passed. The sales suite verified mixed fares, a two-coach hold, crash-safe settlement, release, expiry, automatic promotions, rejected duplicate sales and check-ins, blocked wrong-service checks, invalidated passes and a zero balance after exchange and refund. Storage retained mixed fares, IDs, check-in time and history through a JSON round trip. The real widget test booked two passengers, issued passes, checked a manifest and rejected a second scan, then verified that a £130.00 five-person booking had a £22.50 refund due on a £107.50 replacement. The four pages of the two-person connecting PDF were rasterised at 125 DPI. Apple's Core Image detector decoded four distinct codes matching the four printed references. No physical scanner or payment terminal was used.

### v6.0.1 macOS startup regression

On Apple Silicon with macOS 26.6.2 and Qt 6.8.3, v6.0.0 exited normally with a visible Cocoa plugin, aborted with exit status 134 after marking only that file hidden, and exited normally again after clearing the flag. Its bytes were identical throughout.

The macOS packaging script runs the extracted app with the native Cocoa backend and a clean environment. It repeats the launch with the hidden flag set, checks the flag is preserved, verifies the app signature and checks for leftover temporary plugin directories. Removing the plugin from the test copy must return status 1 with a diagnostic. The output ZIP is published only after all checks pass.

All six local suites passed. With the build kit moved aside, Launch Services opened v6.0.1 from a path containing spaces and Chinese characters with both visible and hidden plugins. The loader trace showed all five Qt frameworks inside the app.
