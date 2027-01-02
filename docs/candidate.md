# Audit an internal Floki package offline

Use `candidate-plan` to inventory an immutable staging directory. Use `audit-candidate` to replay the independent review against those same bytes. Neither command executes the packaged binary, starts a device, connects to a service, writes files or authorizes publication.

| Result | Meaning |
| --- | --- |
| `preflight: PASS` | The [source policy](../pkg/cli/source_audit.blood), staged files, licenses, guides, dependency lock and [asset audit](provenance.md) agree. A valid plan exits 0 even with holds. |
| `status: HOLD` | One or more internal requirements remain open. The audit exits 1. Read `holds` for the affected input or slice. |
| `status: INTERNAL` | Reserved for a fully reviewed internal candidate after adapter retirement. Publication always remains disabled. |
| Exit 2 | Invalid arguments. The command accepts no deployment or publication flags. |

The active [source policy](source-boundary.md) enforces `only_blood_sources: true` with zero committed native adapter files (`native_source_files: []`, `adapters: []`). All twelve historical C, Objective-C, HLSL, and Slang files were retired after completing 107/107 parity across Vulkan (41), D3D12 (33), and Metal (33), clearing the `native.remaining` and `native.parity` holds. Reintroducing any native source file fails `candidate-plan` and `audit-source`.

## Prepare a CPU preflight

Use the [development checks](../README.md#development) on the exact commit. Set `FLOKI` to the built CLI and `APPROVED_LEDGER_SHA256` to the independently reviewed digest of the [built-in Pure Blood calibration ledger](provenance.md). Record the full commit and listing together. On Windows, preserve UTF-8 bytes with LF line endings and no BOM. The example uses a POSIX shell from the repository root.

```sh
set -eu
test -z "$(git status --porcelain=v1 --untracked-files=all)"
revision=$(git rev-parse HEAD)
work=$(mktemp -d)
stage="$work/package"
mkdir -p "$stage/docs" "$work/evidence"
git ls-tree -r --full-tree "$revision" > "$work/tree.txt"
cp "$FLOKI" "$stage/floki"
cp LICENSE-APACHE LICENSE-MIT README.md package.lock "$stage/"
cp docs/benchmark.md docs/provenance.md docs/source-boundary.md "$stage/docs/"
"$FLOKI" candidate-plan "$work/tree.txt" "$revision" "$stage" \
  --ledger-sha256 "$APPROVED_LEDGER_SHA256" > "$work/plan.json"
jq -cj '.plan.sbom' "$work/plan.json" > "$work/evidence/sbom.json"
jq '{preflight,status,publication_authorized,plan_sha256,holds}' "$work/plan.json"
```

The example creates the exact eight-file payload. The executable is stored as `floki` on every platform. Its header must identify a supported Windows, Linux or Apple binary. All other staged bytes must match their Git blobs. Both Floki licenses and the lock also have source-policy pins. The checker regenerates all three Pure Blood built-in recipes directly in memory (`verified_assets == 3`), checks redistribution rights and compares each rights digest with the staged distribution record (`docs/provenance.md`). An extra file, legacy `examples/` directory, SDK, hidden file, link or unlisted entry fails the inventory.

The [SBOM](../pkg/cli/candidate_package.blood) lists file lengths and SHA-256 values, workspace manifests and guides, the zero-adapter Pure Blood boundary (`adapters: []`), and all [locked Blood records](../package.lock), including the audio and math packages and the private Companion dependencies. Blood inherits `walk` and `git.config` from the exact watch commit. Their `git_ref` is null, preserving the absence of a separate tag in the lock. Only `verify` carries `test_only: true`. Keep the SBOM next to the payload under `evidence/`. The artifact digest covers the compact Blood JSON encoding of this SBOM without a line ending. The plan digest also binds the revision, complete listing and adapter comparison plan. The same bytes must produce the same plan on a second machine. Re-run the command there with a trusted CLI.

The host supplies Git and the build process. A plan alone cannot authenticate a listing, prove a clean checkout, grant rights for other assets or establish that a device ran. The license field covers Floki. Review dependency and runtime notices separately before any distribution. Keep the approved ledger and review pins outside the package. Never promote a digest reported by an untrusted collector into a review pin.

## Replay the internal audit

Obtain the review index and its SHA-256 through separate trusted channels. Keep the original plan, listing and recorded files immutable during validation. Never use a fixture to authorize hardware results.

```sh
"$FLOKI" audit-candidate "$work/tree.txt" "$revision" "$stage" \
  --ledger-sha256 "$APPROVED_LEDGER_SHA256" "$work/evidence" "$REVIEW" \
  --reviewed-sha256 "$REVIEW_SHA256"
```

The [review index](../pkg/cli/candidate_evidence.blood) is a strict JSON object. Set `version` to 1. Use lowercase SHA-256 for file pins and full lowercase 40-digit Git revisions. The collector cannot add approval fields. The following entries are mandatory.

| Index field | What the independent reviewer pins |
| --- | --- |
| `plan_sha256` | Reproduced plan for the exact revision and payload. |
| `clean_build_sha256` | Raw bytes of `clean-build.json`. |
| `rollback` | Previously accepted [AbbaBuild](../pkg/verify/abba.blood) with `source_revision`, `build_sha256`, `binary_sha256` and `artifact_sha256`. Its build digest covers `rollback-build.json`. |
| `rollback_listing_sha256`, `rollback_ledger_sha256` | The previous full listing and approved previous ledger. |
| `frame_v1_sha256` | SHA-256 of the original 32-byte frame v1 capture retained as evidence. |
| `proofs` | Four ordered objects with `slice`, `plan_sha256`, `review_sha256` and `evidence_sha256`. Every digest must be distinct across these objects. |

For a Pure Blood candidate, omit `parity_reference_sha256` and `parity_candidate_sha256`. The [auditor](../pkg/cli/candidate.blood) reports `native.parity/parity.unexpected` if either field carries a digest for a retired adapter. Keep current device measurements in the four recorded proofs below.

### Build and rollback files

Keep precisely the following entries and the four device directories in `evidence/`. Unrecognized files fail closed.

| Entries | Validation |
| --- | --- |
| `sbom.json` | Byte-for-byte match with the regenerated inventory. |
| `clean-build.json`, `build.log`, `rebuilt` | Independently pinned receipt, actual log and byte-identical executable from the clean rebuild. |
| `rollback-tree.txt`, `rollback-build.json`, `rollback/`, `restored/` | The old listing and build match the reviewed revision. Reopen the previous payload and the restored installation separately. Each must match the pinned old artifact and binary, including all guides, licenses and assets. |
| `frame-v1.bin`, `frame-v2.bin`, `restored-v1.bin` | The original 32-byte capture and restored copy remain reviewed evidence. The current [frame codec](../pkg/core/frame_v2.blood) accepts only canonical 48-byte v2 records and must reject `frame-v1.bin` without conversion. The reviewer checks that `frame-v2.bin` round-trips and preserves the original width, height, frame, time and seed with no feature bits or view ID. The restored 32 bytes must match the original. |

Keep historical `parity-reference.json` and `parity-candidate.json` files outside `evidence/`. The [inventory check](../pkg/cli/candidate_package.blood) rejects either extra file before reading any device proof.

Both build receipts use `version` 1, `source_revision`, `listing_sha256`, `lock_sha256`, `binary_sha256`, `log_sha256`, `compiler`, `store_vintage`, `status_porcelain`, `command` and `exit_code`. Capture a clean `git status --porcelain=v1 --untracked-files=all` before building. Its output must be empty. Use Blood `0.0.30` and the [CI store vintage](../.github/workflows/ci.yml) `0a10e4f809e611dba4c323af17cec0fd48832b11ae129af8ae524d4661b55787`. After a successful frozen check, run `blood --frozen --read-only-store build floki_cli.main` and record that exact command, the actual log and exit code 0. A development CLI can inventory a stage. Internal review requires the pinned release build.

The previous installation must have a different revision, listing, build, binary and artifact. This rollback check covers versions using the same reviewed lock, toolchain, package layout and adapter policy. Keep older migration paths under separate review. The reviewer must observe the clean rebuild and actual restoration and retain their provenance.

### Four recorded proofs

| Order | Directory | ABBA slice |
| --- | --- | --- |
| 1 | `station/` | `Station` |
| 2 | `after-rain/` | `AfterRain` |
| 3 | `tide-tower/` | `TideTower` |
| 4 | `asset-sync/` | `AssetSync` |

Follow the [benchmark protocol](benchmark.md). Supply canonical Blood JSON without trailing newlines in `plan.json`, `review.json` and every `run-N.json` from ordinal 0 through `4 * blocks - 1`. Include each original `log-N.bin` and the reviewer's `evidence.bin`. The latter binds the independent quality checks and platform evidence. A reviewer must establish actual device use, clean installation, private platform permissions and the scope-specific acceptance criteria before issuing any pins.

All four plans require `Recorded` origin. Arm A must match the independently pinned rollback build. Arm B must match the current revision, clean receipt, executable and artifact. The [streaming validator](../pkg/verify/abba_review.blood) checks each leg, output, resource trace and independent review. Fixtures, skipped runs, inconclusive results and regressions remain on hold. Each accepted comparison must yield `Faster` without issues. Even a complete replay cannot authenticate a reviewer or substitute for inspecting original device and platform records.

Reads are bounded. The listing and general logs are each limited to 4 MiB, each executable to 128 MiB, the SBOM and staged text files to 1 MiB, build receipts and the index to 16 KiB, and each independent evidence file to 64 MiB. ABBA plans, general observations and reviews retain their limits of 16 KiB, 12 MiB and 2 KiB. Keep directory ancestors stable throughout the check.

For Tide Tower, the [reader](../pkg/cli/candidate_evidence.blood) derives the [run limit](benchmark.md) from the pinned presentation count. The 4 MiB log limit can grow only when the decoded workload, sample count and complete desktop span sequence match the plan. In that case allow up to 1,536 bytes plus 432 bytes per presentation if larger. Keep the original trace and its digest. Truncating a log invalidates its review.

The [serialization tests](../pkg/desktop/route_tests.blood) use invalid, maximum-width counters to bound storage. In the historical Blood 0.0.25 sizing baseline, the header occupied 1,230 bytes and a row with its separator occupied 429 bytes. The entire test trace used 4,634,429 bytes at 10,800 frames and 14,058,701 bytes at 32,768. The corresponding [comparison fixtures](../pkg/verify/abba_desktop_tests.blood) used 3,392,767 and 14,007,512 bytes. These sizes describe test data only. They provide no timing or display evidence.
