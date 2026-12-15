# Dependency inventory

NoRef sources are AGPL-3.0-only. Audio in the tests comes from independently
synthesized oscillators and noise; no voice recordings are distributed.

* [WORLD](https://github.com/mmorise/World/tree/c794856b537758a3d300757db2e5e31685a822c2),
  revision c794856b537758a3d300757db2e5e31685a822c2: unmodified CheapTrick,
  D4C, synthesis and supporting files from src/. Copyright (c) 2010 M. Morise.
  BSD-3-Clause; see [upstream terms](../third_party/world/LICENSE.txt).
  Include these terms and their disclaimer alongside binary builds. NoRef
  supplies its own pitch track, onset handling and front end.
* Qt 6.5+ Core, GUI, Widgets, Multimedia, Concurrent and (tests only) Qt Test.
  Shared libraries provided by the system, not copied into this source tree.
  See [Qt licensing](https://doc.qt.io/qt-6/licensing.html).
  Distributors must follow the terms of their Qt build and audio backend.

* [Ayaori SDK 2](https://github.com/Nyan33/ayaori-plugin-sdk)
  provides the C ABI, validation helpers and CMake bundle rules. The
  optional keyboard and plug-in use these headers. Studio integration
  requires SDK 2.2. The SDK headers remain GPL-3.0-only
  with their original notices; see the SDK's LICENSE. Older CI artifacts include `Source/ayaori-plugin-sdk/`. Future binary-only
  packages keep the license and link the exact SDK source in the installed NOTICE. The combination
  uses the permission in section 13 of GPLv3/AGPLv3; NoRef code remains
  AGPL-3.0-only. The SDK host and example modules are separate programs,
  not part of this source distribution.
* Original runtime control artwork in resources/ is provided under
  AGPL-3.0-only. These PNGs are the assets the Qt build consumes. The
  screen, waveform, ticks, position indicator and interaction states are
  drawn by NoRef, not fetched or baked as a fixed-size interface.
