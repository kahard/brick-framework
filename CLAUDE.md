# CLAUDE.md — BRICK Framework

Context for Claude Code (and for anyone coming back after a break). What the
framework offers, per platform and board: [README.md](README.md) (Polish:
[README.pl.md](README.pl.md)).

## The BRICK repositories

| Repository | Role |
|---|---|
| `brick-framework` (this one, public) | interfaces, core, platforms, public boards (`boards/`, imported from the former `brick-boards` repo by git subtree on 2026-10-29) |
| `brick-test-apps` | a board check per board (every part of the board in one round) and demos, shared application code (`apps/shared`: board checks, benchmark, camera viewer and its Python server); this repo is its `libs/brick` submodule |
| `brick-boards-private` (private) | boards of non-public hardware (ST-280 STM32F1, ST-1656 STM32H7) |
| `brick-test-apps-private` (private) | applications for those boards; submodules `libs/brick`, `libs/brick-boards-private`, `libs/brick-test-apps` |

Submodule pins point at commits of feature branches, so pull requests are
merged with a merge commit (never squash or rebase), in dependency order:
framework first, then boards, public apps, private apps.

## Where code goes

- `libs/interfaces` (`brick::interfaces::<area>`): small pure-virtual
  contracts, header only; `brick/Status.h` is the result type. A new interface
  needs a real user, ideally two.
- `libs/core` (`brick::core::<area>`): portable logic. Depends on interfaces
  only: no ESP-IDF, Arduino, HAL, LVGL, OS headers.
- `libs/ui` (`brick::ui`, named Lico): the own light GUI (drawing, fonts,
  images, a widget tree with dirty rectangles, layouts, touch, widgets,
  themes as constexpr data, animations). Depends on interfaces and core;
  fixed point only. It replaces LVGL from 0.4.0 (0.3.0 is the last with it).
  `Widget` is the one base class outside the I<Name> rule (allowed in its
  header). Its assets come from `tools/assets/brick_ui_assets.py`.
- `libs/lvgl` (`brick::lvgl`): LVGL 9 adapters over the interfaces.
- `platforms/<p>` (`brick::platform::esp32`, `::esp8266`, `::stm32::f1`,
  `::stm32::h7`, `::pc`): SDK-bound implementations. STM32 is split per
  family: headers in `include/brick/platform/stm32/{f1,h7}/`, sources in
  `src/` (F1) and `src/h7/`; an application compiles its family's sources only.
- `boards/include/brick/boards/<family>/`: `<Name>BoardTemplate<Features>` +
  `<Name>Board` alias + `<name>/Profile.h` with the wiring. Features are
  `static constexpr bool` flags; disabled peripherals must cost nothing.
- `libs/mocks`: recording test doubles; `tests/brick` (core), `tests/pc`
  (PC platform). Every portable change gets a PC test.

Changing an interface means updating, in the same branch: every platform
implementation, `platforms/pc`, `libs/mocks`, the boards, the tests, the docs.

## Commands

```text
cmake -S . -B build -DBRICK_BUILD_TESTS=ON && cmake --build build
ctest --test-dir build --output-on-failure
make setup                      # once: .venv with clang-format 17
make format                     # before every commit (format-check in CI)
python libs/rules/brick_rules.py --strict libs boards platforms
python libs/rules/test_brick_rules.py
```

Embedded code is not built here. To check an embedded change, build the
applications that use it in `brick-test-apps` (or the private apps) with
their `libs/brick` at this branch: `make build-all FILTER=<platform>` there.
Say which builds and tests ran, and on which hardware, when reporting.

## Rules that are easy to break

From [docs/embedded-coding-rules.md](docs/embedded-coding-rules.md) (all code
except `platforms/pc`, `libs/mocks`, `tests`, `tools`):

- no heap after initialization; large or DMA memory once via `IMemoryProvider`,
- no `std::vector`, `std::string`, `std::function`, `std::map`, smart pointers,
- no lambdas (use a named class or a C callback with `void* context`),
- no exceptions, RTTI, `double`, function-local statics, recursion,
  big stack arrays (> ~256 B),
- waits are bounded; time compared by subtraction, not `<` / `>`,
- fallible operations return `[[nodiscard]] brick::Status`,
- concrete classes are `final`; no busy delays in application code.

A justified exception: `// brick-rules: allow(<rule-id>) <reason>`.

## Conventions

- C++17, clang-format 17 (`.clang-format`), one class per `.h` / `.cpp`,
  English identifiers and comments in plain sentences.
- Conventional Commits: `feat(stm32): ...`, `fix(network): ...`,
  `docs: ...`, `perf(...)`, `refactor(...)!` for breaking changes.
- Branches from `develop`: `feat/...`, `fix/...`, `docs/...`; pull requests
  to `develop`; `master` only for releases. Push and open pull requests only
  when the user asks.
- `CHANGELOG.md` is written **in Polish**: add the entry to the section of
  the version in `VERSION` (`Added` / `Changed`), with measured numbers
  where there are any.
- Keep README.md and README.pl.md in step: platform, board and feature
  tables, when adding or removing one. Platform details belong in
  `platforms/<p>/README.md`, guides in `docs/`.
- Files are stored with LF; on Windows `core.autocrlf=true` gives CRLF in the
  working copy. Do not change line endings or encodings of existing files.

## Release

[VERSIONING.md](VERSIONING.md): `VERSION` holds the version in work with a
suffix (`0.3.0-dev`, `0.3.0-rc.N`); a release candidate is tagged
`vX.Y.Z-rc.N` here and in the test applications and checked on every board;
the release commit goes to `master` with an annotated `vX.Y.Z` tag, the test
applications follow with `libs/brick` at that tag. Tags never move.

## Things learned the hard way

- `RemoteNetworkProtocol.h` has `kProtocolVersion`: the host (e.g. STM32H7)
  and the co-processor (ESP32-S2) must be built from compatible framework
  commits; bump the version on any message change.
- STM32H7 (`platforms/stm32/README.md`): start order is `HAL_Init()`, MPU,
  clock, SDRAM, caches, peripherals. DMA1 loses requests for buffers in AXI
  SRAM while LTDC, DMA2D and the JPEG codec load the bus: UART buffers go to
  D2 SRAM. Raw DMA2D use must clear `TCIF` afterwards.
- `HttpServer` serves one connection at a time with fixed buffers; large
  bodies go through `IHttpBodySink`.
