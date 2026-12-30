# Building and installing

Windows can host the editor source, Git, and the portable checks in WSL. The Catalina Mac is unsuitable for a current iPad SDK. GitHub's standard public runners are the primary build path. A self-hosted modern Mac with Xcode is an alternative for USB pairing and debugging. Xcode Cloud would require checking Apple program access, repository configuration and build-minute terms. No paid service is configured.

## What the virtual Mac can do

The GitHub-hosted Mac runs Xcode, builds an app for the selected SDK and can launch a simulated iPad. The physical iPad is an installation target. It cannot run Xcode. There is no USB link between a hosted runner and the iPad at home. Compiling for ARM64 does not register a device or create a signing identity. The workflow has no Apple account access and uploads an unsigned development build only.

## Simulator first

Use [the workflow](../../.github/workflows/ipad.yml) on the public fork. It runs on a push to `ipad/native` affecting the listed paths. GitHub exposes manual dispatch only if a workflow is also on the default branch. Jobs check repository visibility and use standard public runner labels with read-only repository permissions. No signing secrets are required. Check [the runner specifications](https://docs.github.com/en/actions/reference/runners/github-hosted-runners), [Intel image](https://github.com/actions/runner-images/blob/main/images/macos/macos-26-Readme.md) and [Xcode 27 image](https://github.com/actions/runner-images/blob/main/images/macos/xcode-27-arm64-Readme.md) when a pinned toolchain ages out. Hosted images change and queues vary.

On a compatible Mac from the root of this branch, with CMake and the corresponding iPad simulator runtime installed, run

```bash
export DEVELOPER_DIR=/Applications/Xcode_27.1.app/Contents/Developer
bash ipad/scripts/simulator.sh
```

The script generates the Xcode project, builds the simulator application without device signing, boots an installed iPad, launches the app and requires a fresh marker from a check in the visible controller. It loads Bravura, creates a marching score, checks the point for middle C, enters a two-note chord, reopens the resulting MSCZ and loads the bundled 30-staff exercise. The check renders a full page on the worker queue, verifies that PDFKit can read it, maps a page point back to the final staff and measure with Studio, and presents the preview. Inspect the logs, exact runtime and screenshot. A build without a launch marker is a failure. The screenshot, PDF and build log are short-lived workflow artifacts. A simulator app cannot be installed on a physical iPad.

### Using the simulator download

For a successful run, sign in to GitHub, open the run's **Artifacts** section and download the matching `simulator-evidence` archive. Choose `xcode-27` for Apple silicon or `macos-26-intel` for Intel. Extract the outer artifact, then open a terminal in the extracted folder. With an iPad simulator already booted on a compatible Mac, run

```bash
ditto -x -k Quillstand-simulator.zip .
xcrun simctl install booted Quillstand.app
xcrun simctl launch booted org.quillstand.editor
```

The workflow requests three days of artifact retention. Use the [source at the tested revision](Validation.md) and the build script above if the bundle has expired. Windows and a Catalina Mac can inspect the screenshot and build log. They cannot run this simulator app.

## Physical iPad

[Device build #4](https://github.com/Gamekinger1st/MuseScore/actions/runs/51964001097) succeeded on a standard Intel Mac with Xcode 26.6. The three-day artifact from the first attempt expired on December 29. The [Apple silicon run](https://github.com/Gamekinger1st/MuseScore/actions/runs/52791942733) uses the same app sources and Xcode 26.6 on the standard macOS 26 image. Check the most recent successful attempt for the development ZIP. Each new archive gets its own hash. The [verification record](Validation.md) lists the earlier result.

The separate [device workflow](../../.github/workflows/ipad-device.yml) uses the iPhoneOS SDK and the ARM64 architecture. It runs on changes to its workflow, the app, core, Studio adapter, upstream source, example MSCZ files or iPad CMake file on the public development branch. It checks the device platform, iPad-only target, bundle ID, architecture, resources and archive integrity. No signing identity or provisioning profile is supplied. It does not install or launch on hardware.

**The unsigned IPA cannot be installed directly from Files.** An iPad will require an Apple-approved signature and a provisioning profile for your device. The simulator bundle cannot be used for that purpose. Do not send your account password, private key, certificates or verification codes to this project.

### Apple's personal development route

Only after simulator validation, use a current Mac supporting the device OS. For local development, generate a separate project with signing enabled.

```bash
cmake -S ipad -B build-device -G Xcode -DCMAKE_SYSTEM_NAME=iOS \
  -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0
open build-device/Quillstand.xcodeproj
```

Select the Quillstand target, an available personal development team, a unique bundle identifier and automatic signing. Pair the iPad, trust the host, enable Developer Mode when prompted, select the device and use Run. Free Personal Team provisioning is limited, commonly requiring re-signing after seven days. It does not provide TestFlight distribution. A hosted GitHub runner cannot pair a USB iPad. Paid distribution, registered-device provisioning, App Store Connect and certificate/key management require a separate approval. Never put private keys, tokens or profiles in Git. See [membership options](https://developer.apple.com/support/compare-memberships/), [Apple's SDK support](https://developer.apple.com/support/xcode/) and [TestFlight](https://developer.apple.com/testflight/).

### Using a Windows PC

Windows can download and inspect the build. Use the device workflow's **Artifacts** section while signed in to GitHub. Extract the outer `unsigned-device-development.zip` and keep `Quillstand-device-unsigned.ipa` intact. Keep the matching source link and build log. Compare the outer ZIP hash against the SHA-256 listed in GitHub Actions using PowerShell.

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath .\unsigned-device-development.zip
Expand-Archive -LiteralPath .\unsigned-device-development.zip -DestinationPath .\Quillstand-device
```

To refresh an expired artifact, open [device build #4](https://github.com/Gamekinger1st/MuseScore/actions/runs/51964001097) and use **Re-run jobs**. GitHub normally permits an authorized repository user to rerun an existing job for 30 days. A rerun creates a fresh short-lived artifact from the original commit if the pinned runner and Xcode are still available. Use the checksum from the new run for the new artifact. Check the repository is public and the runner still qualifies for [free standard hosted usage](https://docs.github.com/en/billing/concepts/product-billing/github-actions) before rerunning. No paid macOS plan is needed for the public jobs used here.

For a possible third-party Windows path, [AltStore Classic](https://altstore.io/) describes [re-signing IPA files using personal development certificates](https://github.com/altstoreio/AltStore#readme) and refreshing them via AltServer. It involves trusting third-party software with account access. This workflow has **not** been validated with this IPA, Windows or iPadOS 27. Check current compatibility and Apple's terms before considering it. No third-party account access, installation, certificate changes or recurring refreshes were set up. The Xcode route above is the supported development path.

## License gate

This derivative uses [GPL-3.0-only](../../LICENSE.txt). Retain Studio copyright and source headers. Quillstand is independent working branding without upstream logos. The native target includes the GPL text, [dependency notices](../app/Notices.txt) and SIL Open Font Licenses for the unmodified [Bravura](../../fonts/bravura/LICENSE.txt), [Leland](../../fonts/leland/LICENSE.txt) and [Edwin](../../fonts/edwin/LICENSE.txt) families. The bundled FreeType 2.14.1 build uses its GPLv3 option. The upstream checkout contains other assets which are not bundled by this target. Review the final linked binary, notices and every distributed asset before a release.

Private development and publishing modified source differ from delivering binaries. Provide complete corresponding source, modifications and build scripts for the exact binaries conveyed, and any required installation information. Review GPLv3 sections 5, 6, 10 and 12 against Apple's then-current signing, DRM, beta, redistribution and store terms. If the combined conditions cannot be satisfied, withhold distribution unless permissions are obtained from all relevant rightsholders. Source availability alone does not resolve additional restrictions. TestFlight also requires eligible Apple Developer Program access, App Store Connect, a signed archive and possibly beta review. Neither store route is cleared here. Check [Apple's agreements](https://developer.apple.com/support/terms/) with counsel before public distribution. This is an engineering assessment.
