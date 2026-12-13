# AVILoader

SKSE plugin that lets ESPs add new ActorValueInfo (AVIF) records. The game on its own only loads overrides of the vanilla ones.

A new record gets a name, description, skill data (`AVSK`) and perk tree, but no actor value of its own: it is a form that other plugins look up and use.

Also fixes a bug where an overwrite record with an abbreviation (`ANAM`) but no skill data (`AVSK`) would corrupt skill data.

## Building

```
git submodule update --init --recursive
cmake --preset vs2026-windows-vcpkg
cmake --build --preset vs2026-windows-vcpkg
```
