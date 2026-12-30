#!/usr/bin/env bash
set -euo pipefail
root="$(pwd -P)"
expected=8f47ba17708561dd12dd1b47a92db77ca38af2b2
test "$(git -C _deps/oadec rev-parse HEAD)" = "$expected"
mkdir -p "$root/bundled-tools" "$root/bundled-sources"
cd _deps/oadec
patch="$root/bundled-sources/oadec-0.22.0-experimental-bed.patch"
# The outer repository is initially checked out before the engine's Windows
# autocrlf setting is changed. Normalize only patch line endings, never its
# context or contents, so git apply operates on identical bytes on both OSes.
sed $'s/\r$//' < "$root/patches/oadec-0.22.0-experimental-bed.patch" > "$patch"
if [[ "${RUNNER_OS:-}" == Windows ]]; then
    # Upstream has eol=lf; explicitly refresh the three patched tracked files
    # from the pinned index in case a Windows checkout used CRLF.
    git -c core.autocrlf=false checkout-index --force -- \
        crates/oadec-cli/src/lib.rs crates/oadec-cli/src/object_report.rs \
        crates/oadec-engine/src/damf.rs
fi
git apply --check "$patch"
git apply "$patch"
# Use the exact upstream toolchain and lockfile. Vendor dependencies so the
# archive shipped next to the binary can be rebuilt without a registry fetch.
rustup toolchain install 1.99.1 --profile minimal
cargo +1.99.1 vendor --locked --versioned-dirs vendor > "$root/bundled-sources/oadec-vendor-config.toml"
printf '\n' >> .cargo/config.toml
cat "$root/bundled-sources/oadec-vendor-config.toml" >> .cargo/config.toml
# Test the actual patched engine, including channel-order / metadata remapping.
cargo +1.99.1 test --locked --offline --release -p oadec-engine --lib reconstruct_bed
cargo +1.99.1 build --locked --offline --release -p oadec-cli
exe=oadec
if [[ "${RUNNER_OS:-}" == Windows ]]; then exe=oadec.exe; fi
reported="$(./target/release/"$exe" --version)"
echo "$reported"
[[ "$reported" == *0.22.0* ]]
cp "target/release/$exe" "$root/bundled-tools/"
cp LICENSE "$root/bundled-sources/OADEC-LICENSE"
# Target output and repo bookkeeping are excluded, not source or locked dependencies.
tar --exclude=.git --exclude=target -czf "$root/bundled-sources/oadec-0.22.0-corresponding-source.tar.gz" -C "$root/_deps" oadec
