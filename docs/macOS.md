# Virus C on macOS · Apple Silicon VST3

The plug-in targets macOS 11.0 or later. Use an Apple Silicon Mac and a native arm64 host that scans VST3 instruments. This build does not include an Intel slice or an Audio Unit for Logic. Quit the DAW and any plug-in scanner before installing.

## Choose a build runner

The default workflow builds and tests on Apple Silicon. If GitHub cannot allocate an arm64 runner, select the Intel cross-compilation option under **Run workflow**. Both paths produce the same arm64 format and check the signature after extraction. The Intel job runs the editor tests on Intel and inspects the arm64 exports. Its artifact name ends in `-cross`. Installation and loading still need verification on Apple Silicon.

## Install an Actions build

1. Download the artifact from a trusted run of **Build VST3 on macOS (arm64)**. Extract both ZIP layers if needed. In the inner folder, keep `setup-macos.sh`, `README.md` and `Virus C - Virtual Hardware Editor.vst3` together.
2. Open Terminal, type `cd ` with a trailing space, drag that folder into Terminal, and press Return. Review the script before running it. Run these commands without sudo.

```sh
/bin/bash ./setup-macos.sh
/bin/bash ./setup-macos.sh --check
```

3. Open the DAW, rescan VST3 instruments and look for **Virus C - Virtual Hardware Editor**. If it was rejected earlier, use the host's failed-plug-in rescan. The editor controls external hardware and generates no sound by itself.

The destination is `~/Library/Audio/Plug-Ins/VST3/Virus C - Virtual Hardware Editor.vst3`. To replace an existing user copy, quit the host and run `/bin/bash ./setup-macos.sh --replace`. Setup prints the previous version's backup path under `~/Library/Application Support/Virus C - Virtual Hardware Editor/VST3 Backups`. To roll back, quit the host, move the new bundle out of the VST3 folder and restore the backed-up bundle. A system-wide copy in `/Library/Audio/Plug-Ins/VST3` is left untouched.

## Why the plug-in may not load

**Signature failure.** A VST3 is a signed directory. JUCE can generate `Contents/Resources/moduleinfo.json` after its earlier signing step. A change to a sealed resource can invalidate the signature. The workflow now signs the completed bundle and verifies it after ZIP extraction. If verification fails, discard the damaged download and obtain a fresh build. An older package that lacks the setup script should be replaced with a new build.

**Gatekeeper.** The workflow uses an ad hoc signature. It can check integrity but does not identify a publisher or provide Apple notarization. Downloaded software can carry quarantine metadata. A valid local signature can therefore coexist with an “unidentified developer” warning. Setup preserves quarantine and the Mac's security settings.

If the scan triggers a warning, check **System Settings → Privacy & Security**. Only if you trust the source and macOS offers **Open Anyway** for this specific item, review that prompt and rescan. If the option is absent, use a locally built copy from reviewed source or obtain a Developer ID–signed, notarized release. Never override a malware alert. [Apple explains these checks](https://support.apple.com/en-us/102445).

**Host rejection.** A successful `--check` verifies the installed bundle, not the host's loading policy. Confirm the DAW is running natively, supports VST3 and scans the user folder. Check for a duplicate system-wide installation. A host enforcing library validation may still reject an ad hoc binary. Check the host's scan log and contact its vendor if necessary.

## Build and sign your own local copy

With Xcode Command Line Tools, CMake 3.22 or later and the project's portable link declaration, run this in the source checkout. CMake fetches JUCE when it is not vendored.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build --config Release --target VirusCEditor_VST3
bundle="$PWD/build/VirusCEditor_artefacts/Release/VST3/Virus C - Virtual Hardware Editor.vst3"
/bin/bash scripts/setup-macos.sh --local-build "$bundle"
/bin/bash scripts/setup-macos.sh --check
```

For a standalone copy of the script, substitute its path for `scripts/setup-macos.sh`. Use `--local-build` only on output you compiled yourself. It signs a staged copy after manifest generation, verifies it, then installs it. Add `--replace` to back up an existing installation. The original build stays unchanged. For public releases, use [Developer ID signing and notarization](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution).
