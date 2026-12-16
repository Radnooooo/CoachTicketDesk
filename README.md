# CoachTicketDesk

**v6.3.0 · Return journeys and after-sales care** — Hold both directions together, assign seats to each traveller and issue a pass for every leg. Check people in from the manifest, refund an unused ticket or replace a missed connection without losing the first boarding.

The C++17 console and Qt 6 desktop share the timetable, bookings and transaction history. All journeys, fares and payments are simulated. Use fictional passenger data.

[中文快速上手](docs/quickstart.zh-CN.md) · [Demo](docs/demo.mp4) · [Version history](docs/versions.md) · [Design](docs/design.md) · [Test record](docs/tests.md)

![Passenger journey search](docs/images/passenger.png)

**Before upgrading** — Close both clients and copy the entire station directory, including accounts. This version reads schemas 1–7 and saves schema 7. To return to an older version, restore the saved directory with the matching client.

## Build and test from a clean directory

Run the commands at the repository root. CMake 3.25 or newer supports the one-command workflows. Each configures a release build, compiles with warnings as errors and runs CTest. No download or network connection is required by the project. Generated files stay in the build directories.

### Console with GCC and Ninja

Install g++, Ninja and CMake, then run this one command.

```sh
cmake --workflow --preset gcc
```

Run `./build-gcc/coach_cli --practice` on a Unix shell or `.\build-gcc\coach_cli.exe --practice` in PowerShell. On Windows keep the compiler runtime directory on PATH for a MinGW build. The Windows desktop workflow also builds an MSVC console executable.

The GCC build sets `-std=c++17 -Wall -Wextra -Wpedantic -Werror`. For CMake 3.22–3.24 or a manual build use these equivalent steps. On CMake before 3.24 pass `-DCMAKE_CXX_FLAGS=-Werror` in place of `-DCMAKE_COMPILE_WARNING_AS_ERROR=ON`.

```sh
cmake -S . -B build-gcc -G Ninja -DCOACH_CORE_ONLY=ON -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release -DCMAKE_COMPILE_WARNING_AS_ERROR=ON
cmake --build build-gcc --parallel 4
ctest --test-dir build-gcc --output-on-failure
```

### Windows desktop and console

Use Visual Studio 2022 with the x64 C++ workload and a Qt 6.5+ MSVC x64 SDK providing Widgets and Network. Set `QT_ROOT` to the SDK directory that contains `bin` and `lib`. Adjust the first line to match the local installation.

```powershell
$env:QT_ROOT = "C:\Qt\6.8.3\msvc2022_64"
cmake --workflow --preset windows
$env:Path = "$env:QT_ROOT\bin;$env:Path"
.\build\Release\CoachTicketDesk.exe
```

The preset uses the Visual Studio 17 2022 generator, x64, C++17, `/W4`, `/WX` and `/utf-8`. The Qt SDK is external. A separate convenience package for local testing can be built with `.\scripts\package-windows.ps1 -QtRoot $env:QT_ROOT`. It runs the extracted desktop and console with a system-only PATH. Keep the full extracted directory when running the package.

For another supported Qt toolchain, configure `cmake -S . -B build-qt -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT_ROOT" -DCMAKE_COMPILE_WARNING_AS_ERROR=ON`, then `cmake --build build-qt --config Release --parallel 4` and `ctest --test-dir build-qt -C Release --output-on-failure`. The current local verification was on Windows x64.

### macOS with Apple Clang and the official Qt kit

```sh
export QT_ROOT="$HOME/Qt/6.8.3/macos"
cmake -S . -B build -DCMAKE_PREFIX_PATH="$QT_ROOT" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
open build/CoachTicketDesk.app
```

Run `scripts/package-mac.sh` to produce a local, ad hoc signed app without Apple notarization. The script verifies the signature and launches an extracted copy with both visible and hidden Cocoa plugins. The v6.0.1 startup fix is included. Run the console separately with `./build/coach_cli --practice`.

## First run

- **Console**. Run `coach_cli --practice`. Choose 2 and enter C101 or Aberdeen. Option 3 sells a ticket by service ID or plans a trip by stops when given 0. Options 4–8 manage orders, refunds, standby, exchanges and holds. Option 9 validates or reverses check-ins. A manager can update services with 10 and view the daily report with 11.
- **Desktop**. Choose Manager and **Open practice desk**. D01 opens a manifest for a coach leaving in 30 minutes. X42 demonstrates a full service and standby promotion. T14 demonstrates a delayed connection. Select Passenger at sign-in to try a linked return purchase.
- **Persistent station**. Omit the practice option, create a manager, then create passenger and ticket agent accounts. The timetable is seeded once. Add new future services when sample dates pass. Use fictional names and test passphrases. Terminal entry is visible.
- **Sharing records**. The CLI uses `./data`. The GUI uses a per-user application data directory. To share a station, give both programs `--data-dir ./data` from the same working directory. Close one client before starting the other. A practice session is discarded on exit.
- **Scope**. Prices and payments are simulated. The printed ticket contains a local code. The gate rechecks it against the current station file. There is no remote server, live transport feed or payment service.

## Problems encountered and decisions

| Issue | Change and verification |
|---|---|
| A held seat could inflate the sold count | Compute separate per-section sales and occupancy. A full pending reservation blocks further sales while booked sales remain zero. |
| Refunding one companion could change the meaning of previously issued codes | Keep stable passenger slots. Only that passenger's passes are voided. Four of six codes survived a two-leg refund unchanged. |
| A delayed transfer could become invalid after an otherwise valid sale | Keep the timetable at purchase and assess live connections separately. The tests recover a 10-minute transfer even after the first boarding. |
| Controls disappeared before a new booking card became visible | Check the number of layout items before attaching actions. Widget tests invoke refunds and exchanges with real controls. |
| A Windows offscreen run initially had no fonts | Load installed fonts for that test platform. Native tests also checked narrow layouts at three display scales. |

## Distribution and demonstration

The [desktop workflow](.github/workflows/desktop.yml) runs Windows and macOS checks on pull requests. Successful pushes to main retain the tested ZIPs for seven days. To reproduce the video on macOS, use a Release build with tests enabled and run `scripts/record-demo.sh` with FFmpeg available. The recording uses a scripted in-memory desk.

## Project files

The CMake targets and their responsibilities are documented in [the design](docs/design.md). The [sample network](data/sample/README.md) is embedded in both clients at build time. See [version history](docs/versions.md) for earlier releases. Source archives exclude executables, local accounts and working data.

This is an AI-assisted development implementation. Confirm course permission for Qt, GUI delivery and use of generated work before using it in an assessment.
