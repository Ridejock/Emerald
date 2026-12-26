#pragma once

// M0.5 scaffolding for the zero-SDL simulation library. Gameplay types land in M1.
// This header stays free of SDL, Emerald rendering, and third-party libraries.

namespace NationUnborn {

// Stable name of this library, used by the M0.5 smoke test.
[[nodiscard]] const char* SimLibraryName();

// Scaffold revision. M0.5 is 0; M1 bumps this when real simulation types land.
[[nodiscard]] int SimScaffoldRevision();

} // namespace NationUnborn
