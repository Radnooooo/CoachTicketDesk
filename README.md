# CoachTicketDesk

**v6.0.1 · macOS startup fix** — A hidden Cocoa plugin could make the app quit before sign-in. The updated app can start with hidden Qt plugins and uses the same accounts and bookings as v6.0.0.

**v6.0.0 · Simulated ticket lifecycle** — Enter each traveller, review a time-limited seat hold, record a simulated sale and open the boarding passes. Use Check-in with the number on a pass. Activity shows the local event log. No cards, accounts at banks, payment providers or external services are involved.

![Review a held ticket](docs/images/review.png)

**v5.0.0 · Local workspaces** — On first launch create a manager or open a temporary practice desk. Use the Manager practice profile and select tomorrow for the sample cases below. Ticket agents can sell, refund and rebook. Passenger access is limited to records created by the signed-in passenger. The v4 recording below shows the previous layout.

![Desk home](docs/images/today.png)

[中文快速上手](docs/quickstart.zh-CN.md) · [55-second demo](docs/demo.mp4) · [Version history](docs/versions.md) · [Design and comparison](docs/design.md) · [Test record](docs/tests.md)

Plan a coach journey, reserve the same seat across consecutive stops and manage departures from one desktop. The application uses C++17, Qt 6 Widgets and local files. The timetable, names and sterling prices are fictional. There is no network booking or payment.

![Passenger view of direct and connecting journeys](docs/images/journeys.png)

## Releases

| Version | Functional addition | Interface addition |
| --- | --- | --- |
| [v1](https://github.com/Radnooooo/CoachTicketDesk/tree/v1.0.0) | Segment sales, through bookings, refunds and automatic standby | Trip comparison, seat map and station management |
| [v2](https://github.com/Radnooooo/CoachTicketDesk/tree/v2.0.0) | Group and seat preferences | Adjacent dates, direct filtering and a compact layout |
| [v3](https://github.com/Radnooooo/CoachTicketDesk/tree/v3.0.0) | Daily reporting and simulated capacity changes | Segment charts, waitlist pressure and CSV export |
| [v4](https://github.com/Radnooooo/CoachTicketDesk/tree/v4.0.0) | Cancellation, replacement journeys and PDF tickets | Impact preview, affected-order filter and fare comparison |

## Build and run

Use CMake 3.22 or newer, a C++17 compiler and a matching Qt 6.5+ desktop installation with Widgets. The tested Qt version is 6.8.3. Set the Qt installation path to the directory containing `bin` and `lib`. Run from the repository root.

**macOS** with Apple Clang and the official Qt kit

```sh
export QT_ROOT="$HOME/Qt/6.8.3/macos"
cmake -S . -B build -DCMAKE_PREFIX_PATH="$QT_ROOT" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
open build/CoachTicketDesk.app
```

**Windows** in a Visual Studio 2022 x64 Developer PowerShell

```powershell
$QtRoot = "C:/Qt/6.8.3/msvc2022_64"
$env:Path = "$QtRoot/bin;$env:Path"
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="$QtRoot"
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
./build/Release/CoachTicketDesk.exe
```

For a single build command after setting the Qt path, use `cmake -S . -B build && cmake --build build --config Release` with Qt on CMake's search path. The default target builds the app and tests. CI treats warnings as errors. GCC and Clang use `-std=c++17 -Wall -Wextra -Wpedantic`, MSVC uses `/std:c++17 /W4 /utf-8 /permissive-`.

The domain has no Qt dependency. Run its checks separately with

```sh
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -Iinclude src/*.cpp tests/core.cpp -o core_checks
./core_checks
```

Alternatively configure with `-DCOACH_CORE_ONLY=ON` in a separate build directory.

## Try it

1. The first launch opens tomorrow's Edinburgh to Aberdeen timetable. Select **Lowest price** and two travellers. The T14 and N25 coaches connect in Dundee. Select **Sit together**, **Window seats** or **Aisle seats**. Review the two seat tabs, enter a lead name and confirm. The order appears in **My bookings**.
2. Look up the same name and refund before the first boarding time. Both legs are released together.
3. On the initial sample timetable, X42 is sold out. Join its list or look up **Sam** in **Waiting list**. Refund **Alex** under **All bookings**. Sam moves into a confirmed booking before later requests.
4. In **Services**, filter by C101 or Aberdeen. Select **All dates** to see past departures. Add stations, create an ordered route with cumulative times and fares, then schedule a future service.

![Selecting seats for a two-coach ticket](docs/images/seats.png)

## Deployment and data

With the environment variables above set, run `scripts/package-mac.sh` on macOS or `./scripts/package-windows.ps1 -QtRoot $QtRoot` on Windows. Each script creates a ZIP in `out/`, extracts it and starts the packaged program. The macOS build is ad hoc signed for local use, without Apple notarization. The [desktop workflow](.github/workflows/desktop.yml) retains both tested packages for seven days after a successful push. The `--smoke` option creates temporary data, shows the window and exits. Normal launches persist the data. Compiled apps, Qt kits and passenger data are excluded from Git.

The application writes to a per-user `data/` directory shown in **Overview**. A [sample network](data/sample/network.json) is compiled into the application. Its times are resolved only when creating a new store. Data is local to one trusted desk. The application checks local roles. The OS user still controls the underlying files. Use fictional names.

See the [design notes](docs/design.md) and [test record](docs/tests.md). This is an AI-assisted development implementation. Confirm course permission for Qt, GUI delivery and use of generated work before using it in an assessment.

## Inspect a service

In **Overview**, choose a date and select C101 to compare through availability with the peak load on each segment. For X42, try five seats in the preview. Check the number of promotions before saving a capacity change. **Export CSV** writes anonymous daily totals and per-service segment counts.

![Operational dashboard showing per-segment occupancy and capacity preview](docs/images/segments.png)

## Recover a disrupted journey

Select the row for X20 in **Services** and choose **Cancel service**. Review the consequences before confirming. The affected five-person booking appears in **All bookings**. Choose a replacement or refund. The original reference stays linked to the new order. Export its PDF before boarding. Demo dates are fixed at the first startup. Add a future service after the sample week ends.

![Affected bookings after cancellation](docs/images/disrupted.png)

## Reproduce the demo

On macOS, configure a Release build with tests enabled and run `scripts/record-demo.sh` with FFmpeg available. It runs a scripted Qt session on a fixed in-memory timetable and records only the app's widgets, with captions and a pointer overlay. It never reads the user’s station data.
