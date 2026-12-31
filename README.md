<p align="center"><img src="docs/banner.png" alt="FeatherOS" width="600"></p>

# FeatherOS

**An open-source, AI-native desktop Linux distribution. Built together, worldwide.**

[![GPL-3.0](https://img.shields.io/badge/License-GPL--3.0-blue)](LICENSE)
[![CI](https://github.com/nivas4506/FeatherOS/actions/workflows/build.yml/badge.svg)](https://github.com/nivas4506/FeatherOS/actions/workflows/build.yml)
[![Release](https://img.shields.io/github/v/release/nivas4506/FeatherOS)](https://github.com/nivas4506/FeatherOS/releases)

[![Base: Debian 13 Trixie](https://img.shields.io/badge/Base-Debian%2013%20Trixie-D70A53?logo=debian&logoColor=white)](https://www.debian.org/)
[![Kernel target: Linux 7.3.4](https://img.shields.io/badge/Kernel%20target-Linux%207.3.4-green?logo=linux&logoColor=white)](kernel/)
[![Desktop: KDE Plasma 6](https://img.shields.io/badge/Desktop-KDE%20Plasma%206-1D99F3?logo=kde&logoColor=white)](https://kde.org/plasma-desktop/)
[![Architecture: x86_64](https://img.shields.io/badge/Arch-x86__64-orange)](kernel/)

FeatherOS explores a Debian 13 (Trixie) and KDE Plasma 6 desktop with a custom Linux kernel configuration, local AI tooling, system recovery and Windows guest application integration. The goal is a useful, responsive desktop where AI can assist users while respecting their control and privacy.

**Development status:** Experimental distribution under active development. The repository contains code, packaging, configuration and release artifacts; hardware compatibility, installer safety, AI behavior and security guarantees require further validation. Do not use it as your only operating system or on important data.

[Download a release](https://github.com/nivas4506/FeatherOS/releases) · [Contributor guide](CONTRIBUTING.md) · [Developer onboarding](docs/CONTRIBUTOR_ONBOARDING.md) · [Find a first issue](https://github.com/nivas4506/FeatherOS/issues?q=is%3Aissue+is%3Aopen+label%3A%22good+first+issue%22)

## See the project

![FeatherOS QEMU demo](docs/featheros-demo.gif)

[Recorded demo (MP4)](docs/featheros-demo.mp4) — repository-provided QEMU footage, not a guarantee of current hardware compatibility.

| Boot | Desktop | Launcher |
| --- | --- | --- |
| ![Boot menu](docs/screenshots/01-grub-boot.png) | ![Desktop](docs/screenshots/02-desktop-live.png) | ![Launcher](docs/screenshots/03-app-launcher.png) |

## Try FeatherOS in a virtual machine

The published [v2.6.0 release](https://github.com/nivas4506/FeatherOS/releases/tag/v2.6.0) provides two ISO parts and a SHA-256 checksum. Download all three to an empty directory. On Linux:

```bash
cat featheros-0.1.29-amd64.iso.part.aa featheros-0.1.29-amd64.iso.part.ab > featheros-0.1.29-amd64.iso
sha256sum -c featheros-0.1.29-amd64.iso.sha256
```

On Windows CMD, use `copy /b featheros-0.1.29-amd64.iso.part.aa + featheros-0.1.29-amd64.iso.part.ab featheros-0.1.29-amd64.iso`. In PowerShell, use `Get-FileHash featheros-0.1.29-amd64.iso -Algorithm SHA256` and compare the digest with the downloaded checksum file. Stop if verification fails.

Use an x86-64 VM with an isolated virtual disk (4 GB RAM and 25 GB virtual disk are suggested starting points, not validated minimums). Boot the ISO as a virtual CD-ROM. For Windows hosts with QEMU, the existing [launcher](tools/run_qemu_iso.bat) selects an ISO from `out\` and may attach an existing virtual disk there; use an empty test checkout or a disposable disk. Never select a physical disk or expose sensitive host folders during testing. Checksum verification detects mismatches; it is not independent proof of authenticity.

## Explore the source

| Area | Source | What you can work on |
| --- | --- | --- |
| AI core | [src/](src/), [AI package](packages/featheros-ai/) | C daemon, CLI, GTK3 assistant, SDK and local indexing |
| Models | [featheros-llama](packages/featheros-llama/) | Local inference packaging and model documentation |
| Desktop | [packages/](packages/), [shell](packages/featheros-shell/) | KDE/Qt/QML, native applications and accessibility |
| Kernel & build | [kernel/](kernel/), [build/](build/) | Kernel configuration, Debian packages, ISO tooling |
| Installer & recovery | [installer](packages/featheros-installer/), [recovery](packages/featheros-recovery/) | VM-based installation and recovery validation |
| Windows guest integration | [winmode](packages/featheros-winmode/), [rdp](packages/featheros-rdp/) | KVM/RemoteApp integration, which requires a separately licensed guest |
| Benchmarks | [benchmarks/](benchmarks/README.md) | Reproduction and transparent methodology |

See the [architecture specification](docs/FEATHEROS_ARCHITECTURE.md) and the [agentic kernel plan](plan.md) for design context. The plan contains proposed work; it is not a checklist of proven capabilities. AI inference belongs in userspace. Kernel features are intended to support isolation and resource management, not to establish a proven security boundary by themselves.

## Develop without building an entire OS

Start with the [onboarding guide](docs/CONTRIBUTOR_ONBOARDING.md) for the component-level compile and syntax checks that mirror CI. The current workflow builds selected C/GTK AI components and an SDK example, stages installation and checks shell syntax. It does not establish a successful full ISO build, physical installation, model inference or security audit.

Full ISO builds are optional for many contributions. The existing entry points are `bash build-iso.sh` on Linux/WSL and `.\build-iso.ps1` on Windows with Docker Desktop/WSL 2. The scripts use privileged Docker, shared cache volumes and network downloads; review them before running them, and prefer an isolated development machine. The ISO is written to `out/`, with its version sourced from the base package changelog.

## Join the worldwide contributor community

You do not need to be a kernel engineer to help. Documentation writers, internationalization volunteers, VM testers, accessibility contributors, designers and first-time open-source developers are welcome.

1. Read [CONTRIBUTING.md](CONTRIBUTING.md) and the [Code of Conduct](CODE_OF_CONDUCT.md).
2. Pick one [open issue](https://github.com/nivas4506/FeatherOS/issues), or propose a small change with its expected outcome.
3. Fork, work in a branch, run the relevant checks, and open a pull request with evidence.
4. Share feedback and help others review changes respectfully. We work asynchronously across time zones.

Use GitHub issues for actionable work; if Discussions is enabled later, use it for introductions and broader questions. English is the shared working language; contributions and translations from all regions are welcome.

## More documentation

- [Changelog](CHANGELOG.md) and [releases](https://github.com/nivas4506/FeatherOS/releases)
- [Security reporting](SECURITY.md): never post vulnerability details publicly.
- [Benchmark methodology and raw results](benchmarks/README.md): results are limited to the described test environment.
- [Branding and attribution](branding/CREDITS.md)
- [CI workflow](.github/workflows/build.yml)

## License

FeatherOS's repository license is [GNU GPL v3.0](LICENSE). Upstream projects, dependencies, model weights and artwork may have separate licenses and notices; preserve those terms and attributions. FeatherOS builds on Debian, KDE, Linux, Calamares, Kicksecure and other open-source projects; it is not an official distribution of those projects.
