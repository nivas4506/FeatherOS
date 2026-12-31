# Contributing to FeatherOS

Welcome! Contributors from every country, time zone and experience level are invited. Code is only one way to help: documentation, translations, accessibility reviews, VM testing, design and reproducibility work are valuable too.

## Choose a task

- Search [open issues](https://github.com/nivas4506/FeatherOS/issues) before opening one.
- Start with [good first issues](https://github.com/nivas4506/FeatherOS/issues?q=is%3Aissue+is%3Aopen+label%3A%22good+first+issue%22) or [help wanted](https://github.com/nivas4506/FeatherOS/issues?q=is%3Aissue+is%3Aopen+label%3A%22help+wanted%22).
- Comment with your plan. No assignment is needed to ask questions, but coordinate before starting a large change. If you need to step away, leave a short update so someone else can continue.
- Propose major changes in an issue first. Keep public discussions in English where possible; imperfect English is welcome.

## Set up a contribution

Follow [developer onboarding](docs/CONTRIBUTOR_ONBOARDING.md) to choose a safe environment and run the existing component checks. Use only disposable VMs or test disks for install, recovery, privileged, and kernel work. Do not run untrusted AI actions or share personal files.

Fork the project in GitHub, clone your fork, then:

```bash
git clone https://github.com/YOUR-USERNAME/FeatherOS.git
cd FeatherOS
git remote add upstream https://github.com/nivas4506/FeatherOS.git
git fetch upstream
git switch -c fix/short-description upstream/main
```

Replace YOUR-USERNAME with your GitHub login. Review existing code and nearby patterns before editing.

## Change and test

- Keep each PR focused. Follow neighboring C/C++, QML, shell and packaging style.
- For AI components, run the staged build and SDK compile described in onboarding. For scripts, run relevant syntax checks. For UI changes provide screenshots or a brief VM recording with accessibility notes. For kernel, ISO or recovery changes give a reproducible, isolated test plan and results.
- Document limitations, failures and untested cases. Passing CI is not evidence of a full-system build or security validation.
- Never commit credentials, private logs, generated ISOs, build caches or unrelated binaries. Preserve applicable upstream licenses and attribution. Use only assets and code you have the right to contribute.
- For AI-assisted edits, review the output yourself, verify licensing and run relevant checks; explain material AI-generated changes when helpful.

```bash
git status
git diff --check
git add path/to/changed-file
git commit -m "docs: describe the developer setup"
git push -u origin fix/short-description
```

Open a PR against `nivas4506/FeatherOS:main`, link the related issue, describe scope and include exact verification commands/results. Review feedback in the PR and update the same branch. Maintainers may request revisions before merging; nobody is promised a merge or response deadline. Aim for helpful, patient asynchronous reviews.

## Safety and community

Read [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md). For security vulnerabilities, follow [SECURITY.md](SECURITY.md), not ordinary public issues. If private vulnerability reporting is not enabled, do not disclose the details publicly; ask the maintainer for a private reporting channel without describing the vulnerability.

Contributions must comply with the repository's [GPL-3.0 license](LICENSE) and any applicable component licenses. No new CLA or sign-off requirement is introduced by this guide.
