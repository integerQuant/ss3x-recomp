# Current handoff

One Main owns native Replay, gameplay, software input and runtime integration.
Use [workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md),
[plan](../knowledge/Development%20plan.md) and workspace AGENTS. Two bounded Terra
subagents may support Main; they do not own a runtime slot. Local commits only.

## Current responsibility

The owner prioritizes whole-screen square/tiling artifacts and localized frame
loss. Uber tricks are deferred. Owner manual evidence confirms playable 1280×960
at 4:3: Snow Jam near 60 fps except repeated hotspots, Metro City usually below
60. Trick-boost shading is owner-confirmed correct.

The one authorized controlled Snow Jam run is complete. No further game launch is
authorized. Real frontend/input reached 64% in captures, then Player second physics
phase returned ENOTSUP while airborne; operation95/cleanup0. Preserve its genuine
failure and authentic saves. No game clock, VSync or authored state was changed.

## Source and next checkpoint

The red HUD arrow's highlighted notch and blocks also exist in the original BC3
atlas. Whole-screen tiling remains unattributed. Captures contain fractional window
sampling; native resize recreates the SDL window and loses requested placement.
[Graphics presentation](../knowledge/Graphics%20presentation.md) owns evidence and
limits. Do not replace textures or alter pacing based on this comparison alone.

Timed race profiling identifies inexact-exception raising and full scene-tree
counting as major sampled CPU costs. It has no per-frame timing or slow-location
markers; modest coarse GPU use does not establish the FPS bottleneck. Both numeric
copies now check actual x87 flags/masks before skipping a redundant glibc raise;
cleared flags and pending exceptions retain the original call. Values, rounding,
MXCSR and thread policy stay unchanged. Production compilation and both copies'
old/new numeric/exception-context qualification passed. A multiplication
microbenchmark is about eight times faster; no gameplay FPS gain is measured.

Next: pursue supported artifact attribution, exact nearby-query/mesh cost reduction,
and the actual second-physics refusal through their full production contracts.
[Gameplay status](../knowledge/Gameplay%20status.md) owns current runtime limits;
raw captures, profiles, hashes and host paths remain in ignored context.
