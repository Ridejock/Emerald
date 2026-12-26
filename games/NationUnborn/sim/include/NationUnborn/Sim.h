#pragma once

// Zero-SDL simulation library for A Nation Unborn. Gameplay types live in the
// other NationUnborn headers. This header stays free of SDL, Emerald rendering,
// and third-party libraries.

namespace NationUnborn {

// Stable name of this library, used by the smoke test.
[[nodiscard]] const char* SimLibraryName();

// Scaffold revision. M0.5 was 0; M1 is 1; M2 is 2; M3 is 3; M4 is 4 with AI and replay.
[[nodiscard]] int SimScaffoldRevision();

} // namespace NationUnborn
