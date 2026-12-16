# Release history and acceptance criteria

## v1.0.0 • Timetable and ticket desk

| Need | Implemented behaviour | Evidence |
| --- | --- | --- |
| Plan before selling | Time-bounded direct and one-change search with three sort orders and separate standby journeys | Fixed-clock connection tests and GUI search |
| Sell without overbooking | Continuous seats, manual selection, three recommendation methods, group validation and atomic through orders | Segment conflict tests, manual seat 8, full second leg |
| Manage supply | Station and route editors, dated services, booked peak and capacity changes | GUI creates a station, route and service |
| Handle exceptions | Whole-order refunds, automatic standby promotion, queue withdrawal and durable recovery | Transaction tests and restart after a damaged file |
| Run on two desktops | Shared Qt 6 Widgets interface with separate CMake targets for business logic, storage and UI | Native application smoke test and deployment workflow |

The repository records AI-assisted implementation and verification. It makes no claims about team member contributions or instructor approval.

## v2.0.0 • Group travel and faster comparison

| Requirement raised after v1 | How to verify |
| --- | --- |
| Offer seats together, by the window or on the aisle without hiding other available seats | A party of two gets an intact pair when possible. Aisle seats across the central gap do not count as a pair. Groups can still choose seats manually. |
| Reduce repeated data entry when comparing dates and direct journeys | Select adjacent dates without changing the route or party. Direct-only results exclude connections. |
| Make small windows and group fares easier to read | The search form wraps before fields overlap. Group prices show the party size. Seat rows show the aisle and occupied places. |

## v3.0.0 • Daily operations

| Requirement raised after v2 | How to verify |
| --- | --- |
| Distinguish low network occupancy from a single overloaded segment | Group by service start date, count boardings and occupied seat segments, rank individual services by peak load and inspect a selected coach. |
| Make standby pressure actionable | Show groups and passengers still waiting. Exclude expired and withdrawn requests. Identify the busiest segment and suggest reviewing capacity when demand is unmet. |
| Share aggregate results without passenger details | Export the selected day as a CSV and verify counts after sales, refunds and promotions. No passenger identifier or name is exported. |

## v4.0.0 • Service disruptions and travel documents

| Requirement raised after v3 | How to verify |
| --- | --- |
| Prevent cancellations from silently invalidating existing tickets | Preview affected bookings and waitlist groups before cancelling. Block an already started journey. Close sales and preserve original orders as a visible history. |
| Give affected passengers a choice | Offer viable replacements for the same endpoints and entire group with a fare difference, or refund. Recheck the complete replacement before saving. |
| Make ticket details usable away from the desk | Export a confirmed ticket with passenger, reference, itinerary, seat numbers and group fare. Expired or superseded tickets cannot be exported. |

## v5.0.0 • Local workspaces

The manager sets up the device, can add or disable staff accounts and can view and change the timetable. A ticket agent starts with the next departures and can open a new sale or look up an existing booking. Passengers can register and can only operate their own bookings. Practice mode is temporary. First-time local use seeds the timetable without sample sales. Namesakes and legacy unassigned orders remain separate.

Search shows lowest daily totals, direct and connecting options, fastest journeys, recent searches and expandable stops. The cabin recommends seats without exposing the allocator. A warning identifies separated groups. Staff have a model-backed list with detail, service, status and date filters. Keyboard shortcuts include New, Find, Ctrl/Cmd+J and Ctrl/Cmd+comma.

## v6.0.0 • Sales, replacements and check-in

Record names and fare classes for up to eight people. Review a five-minute seat hold and issue a pass for each traveller and leg. Scan a local code into the selected service, or enter the number by hand. A hold can be released or resumed in Bookings. All adjustments are simulations. The rebooking list compares departure times, arrival, route, seats and group fare against the original. Acknowledging the adjustment and confirming reissues all legs atomically.

## v6.0.1 • macOS startup

Qt can skip a bundled plugin marked hidden by macOS. Before opening a window, the app makes a private temporary copy of each hidden Qt plugin and adds that directory to the plugin search path. The directory is removed on normal exit. A missing Cocoa plugin now produces a native error message before Qt starts. The application identifier and local data format are unchanged.

## v6.3.0 • Console, linked returns and connection recovery

- Search a public timetable, edit a seat hold and use the same station from the C++17 console or the Qt desktop. Only one client can open the station at a time.
- Assign seats per traveller. Reserve and issue a return trip together, then manage each direction independently. Refund individual unused tickets and preserve the remaining passes.
- Check in from the manifest, undo an incorrect scan, record delays and replace the second leg of an affected connection. Retain the original departure times and the first boarding.
- Preview recurring schedules, reconcile transactions and validate a backup before restoring it. See the [test record](tests.md) and [practice guide](quickstart.zh-CN.md).

Close both clients and back up the complete station directory before opening an older station. Saving writes schema 7. Earlier applications require their original data files.
