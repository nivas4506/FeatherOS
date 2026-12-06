# Security Policy

## Reporting a Vulnerability

Please do **not** report security vulnerabilities in a public GitHub issue or discussion. Instead, use GitHub's private **Report a vulnerability** advisory form under the repository's **Security** tab so details remain confidential until a fix is released.

Include:
- A clear description of the issue and potential impact
- Steps to reproduce
- Your FeatherOS version (`Settings -> System -> About` or `/etc/os-release`) and kernel (`uname -r`)

## Scope

This policy covers:
- FeatherOS's Local AI subsystem (`packages/featheros-ai` / `src/`: `featherd`, `feather-ai`, `feather-hud`, `feather-assistant`, `feather-rag`)
- Custom kernel packaging (`kernel/`) and ISO build pipeline (`build/`)
- FeatherOS desktop, installer, recovery, and Windows Mode packages (`packages/featheros-*`)

### Upstream Components
- FeatherOS builds upon **Debian 13 (Trixie)**, **KDE Plasma 6**, **Kicksecure**, the **Linux Kernel**, and **[Wild OS (`wildorigins/wildos`)](https://github.com/wildorigins/wildos)**. Vulnerabilities originating in upstream packages should also be reported to the respective upstream project.
- Guest Windows installations running inside **Windows Mode** (`featheros-winmode`) are maintained by Microsoft; FeatherOS's security boundary covers how KVM/libvirt/AppArmor isolate the Windows VM on the host.
