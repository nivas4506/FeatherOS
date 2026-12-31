# Developer onboarding

This guide follows paths and build commands currently present in FeatherOS. The workflow is a component check, not an installation or security certification.

## Choose your environment

| Contribution | Suggested environment |
| --- | --- |
| Documentation, translations, design notes | GitHub or a local Git checkout |
| C/GTK AI core and shell scripts | Disposable Debian/Ubuntu Linux development VM or WSL |
| KDE/Qt packages, kernel, installation, recovery | Isolated Linux build VM and disposable QEMU test VM |

A full ISO build is not required for most first issues. Use [CONTRIBUTING.md](../CONTRIBUTING.md) to fork and create a branch. Do not attach physical disks or real personal data to test VMs.

## Component checks (mirrors CI)

Run from the repository root on a Debian/Ubuntu-family development environment. Review package installation and source before executing anything. The following stages files into a new temporary directory, so it does not install FeatherOS binaries on the host.

```bash
sudo apt-get update
sudo apt-get install -y gcc make pkg-config libgtk-3-dev

scratch=$(mktemp -d)
mkdir -p "$scratch/build/src"
cp -r packages/featheros-ai/. "$scratch/build/"
cp -r src/ai-daemon src/tools src/desktop src/include "$scratch/build/src/"
make -C "$scratch/build" all
make -C "$scratch/build" DESTDIR="$scratch/stage" install

gcc -O2 -Wall -Wextra -Isrc/include examples/feather-sdk/hello-ai.c \
    -o "$scratch/hello-ai" $(pkg-config --cflags --libs gtk+-3.0)
```

Stop on an error and record the failing command and output. The installed files are staged under the temporary directory; do not start the host daemon or run arbitrary agent commands. Remove the temporary directory only after inspecting the results and confirming it is the directory created above.

```bash
bash -n build/build.sh
bash -n build/incremental.sh
bash -n build-iso.sh
bash -n kernel/build-kernel-deb.sh
bash -n tools/fetch-rebuilds.sh
for hook in build/hooks/*.sh; do
    bash -n "$hook" || exit 1
done
git diff --check
```

Compare with [CI](../.github/workflows/build.yml) if dependencies or commands change. Report the exact host version, compiler and commit tested. Syntax checks do not exercise runtime behavior.

## Full build and VM testing (optional)

The root [Bash launcher](../build-iso.sh) requires Git and Docker; the [PowerShell launcher](../build-iso.ps1) expects Docker Desktop with WSL 2. The existing README's earlier guidance recommended 16 GB host RAM and roughly 35 GB free storage; actual usage can vary substantially. Both launchers use privileged containers. Read the scripts and use an isolated development machine; never use untrusted changes with privileged Docker.

Linux/WSL: `bash build-iso.sh`. Windows PowerShell: `.\build-iso.ps1`. The `--incremental` option reuses prior build state. The Bash `--packages` option can select changed packages relative to main, or explicit package names via `FEATHEROS_ONLY`; see the script before use. Avoid publishing or modifying repository keys. The build reads the ISO version from the base package changelog and writes into `out/`.

Use a disposable virtual disk for boot and installer tests, and keep original release checksum evidence. See [README](../README.md) for a verified-file-name download workflow and [architecture](FEATHEROS_ARCHITECTURE.md) for component context. For Windows QEMU, [tools/run_qemu_iso.bat](../tools/run_qemu_iso.bat) can attach an existing disk from `out/`; inspect it before testing.

## Report reproducible results

Share the exact Git commit/release, host OS, VM hypervisor, CPU architecture, memory, virtual disk size, command and expected/observed behavior. For performance comparisons, include the [benchmark methodology](../benchmarks/README.md), limitations and raw measurements. Redact usernames, paths, keys, tokens, serial numbers, crash contents and personal data before posting. Report security vulnerabilities privately per [SECURITY.md](../SECURITY.md).
