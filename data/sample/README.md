# Practice timetable

Both clients compile `network.json` into their resources. The nine template services run tomorrow. Eight additional dates extend the schedule from yesterday through seven days from today. The initial timetable contains 81 departures. A persistent station starts with no example orders. Reopening it keeps the original dates.

Practice mode uses an in-memory copy that includes example orders. It also adds D01 at the current time plus 30 minutes and N26 tomorrow at 12:10. The resulting 83 departures include these exercises.

| Scenario | Data and result |
|---|---|
| Timetable | Filter by C101 or Aberdeen. Each C101 date is independent. |
| Whole and partial journeys | Seat 4 on C101 is reused at Dundee on non-overlapping sections. |
| Standby | X42 tomorrow has four occupied seats. Refund Alex's group and Sam is promoted. |
| Boarding | D01 has two travellers already booked. Check one in and refund the unused companion. |
| Transfer | Delay tomorrow's T14 by 25 minutes. The interval before N25 falls to 10 minutes and N26 provides a replacement. |

The supplied `shifts.csv` and `waitlist.csv` illustrate the original nine-service template. The program regenerates its complete CSV views in the active data directory from `desk.json`. The real files include resolved dates, peak sales, peak occupancy and expected departure times. Credentials and private station files are excluded from the sample.
