# Graphics presentation

Native Source rendering and MAIN window presentation share typed queue, Vulkan
and captured-frame owners. [Gameplay status](Gameplay%20status.md) owns observed
progress; this note owns the current presentation responsibility.

## Ownership

[Renderer frames](../ports/xbox/native/game/native_renderer_frame.c) execute the
prior command-bank tail, present, begin capture, clear, rotate/sort, execute early
commands and flush. Real submission/retirement precedes texture-reader release.
[Graphics](../ports/xbox/native/game/native_graphics_owner.c) retains queued draws,
targets and image operations through their actual completion or cancellation.

[The graphics core](../ports/xbox/native/game/startup_native_graphics.c) submits
Source jobs and retains the exact presentation ticket. MAIN pumps actual window
and GPU work, publishes the genuine presentation receipt and acknowledges it.
A failed presentation is abandoned only through its real candidate/disposal rules;
an already presented nonterminal frame must complete its acknowledgement.

[Title entry](../ports/xbox/native/game/native_title_entry.c) retains the first
MAIN graphics failure separately from Source and cleanup errors. Source can receive
a generic state failure when MAIN aborts its pending presentation. The title now
reports the retained MAIN queue/window/frame/Vulkan cause once, before retirement
can obscure it. Exit behavior and ownership are unchanged.

## Current boundary

The resumed race stops at Source presentation with graphics `STATE`, no direct
Vulkan cause in that Source report, and completed error retirement. The original
MAIN cause was retained but absent from the log; it cannot be reconstructed from
the saved Source report. The new cause report is source-reviewed and production-compiled, runtime-unverified.

Complete candidate creation, retry, receipt/ticket identity, captured-frame/display
replay and disposal through all real caller variants before another qualification.
Do not relax admission, manufacture completion or infer the cause from `STATE`.
The next combined check must establish the original failing owner, sustained riding
and successful return/reentry. Geometry is a separate unresolved rendering defect.
