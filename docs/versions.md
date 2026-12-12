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
