# Evidence

Evidence describes what was observed and its limits. A component receipt does
not establish completion of its parent service or the whole game.

## Where records belong

Keep raw disassembly, addresses, hashes, logs and private candidates outside Git.
Machine locations and the current receipt/recovery index belong in ignored
`.local/context/`. Maintained system notes describe behavior, ownership and open
contracts, with links to canonical code.

The local index retains stopped-session handoffs, motion and course-transition
receipts, Replay recovery evidence, original analysis and private proposal states.
An unavailable local record is not permission to infer its result or rerun work.

## Reading a receipt

Check the exact source/binary identity, real entry path, inputs, observed behavior
and remaining limitation. Do not relabel an older binary as the current source.
Distinguish private proposals, integrated code, review and runtime verification.
A preserved installed title can differ from both current source and test binaries.

The validation wrapper records its selected target and executable path. For title
compilation, use `--target ssx3_native_title --build-only`: the receipt hashes the
result after the build and records no runtime stage. Older receipts that ran title compilation as a command under the lifecycle wrapper
hash its lifecycle binary. Their separate title/source records retain the actual
title identity.
Existing receipts remain unchanged; compilation is never gameplay acceptance.

## Original reference

Supported USA XBE SHA-256:
`2034045294146fb707837ed4c4f55470a5a8895368fdfbe2973d08dbba680097`.

Use saved original analysis first, then authenticated mapped disassembly.
Original addresses identify evidence; they are not native runtime identities.
See [documentation rules](Documentation%20rules.md) and
[repository boundaries](../docs/repository-layout.md).
