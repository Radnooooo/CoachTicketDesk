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
