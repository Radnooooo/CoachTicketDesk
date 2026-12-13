# Test record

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

## v2 regression checks

The core suite passed 42 checks. With seats 1 and 4 occupied, an adjacent pair was expected at 5 and 6 and selected there. A window request returned 5 and 8. An aisle request returned 2 and 3. The four-person recommendation occupied a whole row. Seven free seats yielded seven selections and an eight-person request yielded none. In the GUI, moving one day forward and back preserved the route, the direct-only filter returned three options and choosing aisle seats checked 2 and 3. The 960 × 640 search view wrapped into two rows.

## v3 regression checks

For a two-seat service with a different occupied seat on each of two segments, the report correctly showed peak occupancy of 1, through availability of 0 and £9 in fares. After withdrawal, refund and automatic promotion, the confirmed fare was £13, three seat segments were occupied and no active groups remained. Empty dates produced 0% utilization. The sample report produced nine rows with no passenger names. The GUI also exercises navigation from a segment chart into the filtered service list.

Previewing five seats on X42 predicted one promotion and zero through seats. The stored capacity remained four and Sam was still waiting. Confirming a separate increase on C101 changed its real capacity from 32 to 35. The core suite passed 48 checks.

## v4 regression checks

The core suite passed 67 explicit checks including a blocked cancellation during a connection, repeated cancellation, an unavailable replacement, preserving endpoints, failed-save rollback and a later involuntary refund. The widget suite selected X20, confirmed the impact, replaced the five-person booking and verified the new reference. The PDF test verified direct and connecting exports and rejected an already refunded ticket. The long station name and Chinese passenger example was rendered with Poppler and inspected for clipping. An injected clock moved from 07:59 to 08:00. Checkout closed while retaining the unsaved passenger name. A service table left open updated its departure message.

The independent inventory test uses a seeded generator and a separate two-dimensional grid. After each of 1,200 actions it checks 21 possible intervals, group suggestions, occupancy, waiting eligibility and the report. There were 447 initial sales, 339 queued groups, 339 refunds and 75 withdrawals. Refunds triggered 122 automatic promotions. All checks passed.

A normal CTest run contains five test programs or modes. The desktop workflow uses Apple Clang and MSVC with warnings treated as errors. The GUI test uses Qt's offscreen platform with the real widgets. The deployment step extracts the ZIP and launches its window in smoke mode on the hosted runner. A hosted runner has build tools installed. End-user machines with no compiler or supporting runtimes were not independently tested.

## v5 regression checks

Five local test suites passed. An identically named passenger could not see or refund someone else's booking. The ticket agent could view the booking but could not change stations. A disabled account failed to sign in. After changing a passphrase only the new one worked. Registration, manager bootstrap protection, practice isolation, role navigation, split pair warnings, persistent date filters, booking lookup and timed departures were checked. The sign-in and desk windows were reviewed at desktop size, with search also at 960 × 640.

## v6 regression checks

Six local suites passed. The sales suite verified mixed fares, a two-coach hold, crash-safe settlement, release, expiry, automatic promotions, rejected duplicate sales and check-ins, blocked wrong-service checks, invalidated passes and a zero balance after exchange and refund. Storage retained mixed fares, IDs, check-in time and history through a JSON round trip. The real widget test booked two passengers, issued passes, checked a manifest and rejected a second scan, then verified that a £130.00 five-person booking had a £22.50 refund due on a £107.50 replacement. The four pages of the two-person connecting PDF were rasterised at 125 DPI. Apple's Core Image detector decoded four distinct codes matching the four printed references. No physical scanner or payment terminal was used.

## v6.0.1 macOS startup regression

On Apple Silicon with macOS 26.6.2 and Qt 6.8.3, v6.0.0 exited normally with a visible Cocoa plugin, aborted with exit status 134 after marking only that file hidden, and exited normally again after clearing the flag. Its bytes were identical throughout.

The macOS packaging script runs the extracted app with the native Cocoa backend and a clean environment. It repeats the launch with the hidden flag set, checks the flag is preserved, verifies the app signature and checks for leftover temporary plugin directories. Removing the plugin from the test copy must return status 1 with a diagnostic. The output ZIP is published only after all checks pass.

All six local suites passed. With the build kit moved aside, Launch Services opened v6.0.1 from a path containing spaces and Chinese characters with both visible and hidden plugins. The loader trace showed all five Qt frameworks inside the app.
