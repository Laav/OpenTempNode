"""Append custom_link_flags from platformio.ini directly to the linker driver.

PlatformIO strips or mishandles driver flags like -fsanitize=... or --coverage
when prefixed with -Wl, (because ld does not understand compiler driver flags).
"""

Import("env")  # type: ignore[name-defined]  # noqa: F821

raw = env.GetProjectOption("custom_link_flags", "").strip()  # type: ignore[name-defined]  # noqa: F821
if raw:
    env.Append(LINKFLAGS=raw.split())  # type: ignore[name-defined]  # noqa: F821
