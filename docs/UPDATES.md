# Updates: how the app finds and installs new versions

## Short version
- No separate server and no private repo. **GitHub Releases on this public repo is the update server.**
- A private repo would not work: the app would need a secret token inside it to read a private repo, and anything inside a public app is not secret.
- Every release is **signed**. The app holds the public key and refuses an update whose signature does not match.

## What the user sees
1. A small dot on SETTINGS when a newer version exists.
2. Settings shows the new version and what changed, with one button: UPDATE.
3. The app downloads the installer for this computer, checks it, and offers to install it. Scenes, pads and settings stay.

## How it works
1. Releasing: a version tag (for example `v0.6.0`) starts the release workflow. It builds the Windows, macOS and Linux installers and attaches them to the GitHub release.
2. The workflow also writes `latest.json` (version, notes, one download address and SHA-256 per system) and signs it with an Ed25519 key. The private key lives only in this repo's Actions secrets. The public key is compiled into the app.
3. Checking: the app reads `https://github.com/SpeakingColors/Streameowr/releases/latest/download/latest.json` and its signature. If the signature is good and the version is newer, the dot shows.
4. Updating: the app downloads the installer, compares its SHA-256 with the signed list, then starts it.

## Privacy
- This is the only time the app goes online. It contacts GitHub only, and sends nothing about the user or the computer beyond what any download sends (the IP address, seen by GitHub).
- Settings has two choices: "Check when the app starts" and "Only when I ask". Offline installers keep working without any of this.

## Status
- Since 0.7.0 the release workflow signs `latest.json` with the `UPDATE_KEY` repository secret and publishes `latest.json.sig`. The public key is in `native/app/update_pubkey.txt` and is compiled into the app. An update with a missing or wrong signature is ignored.

## Still to decide
- Windows shows a SmartScreen warning for unsigned installers. Free signing for open source (SignPath Foundation) is the plan.
- macOS shows the unidentified developer warning; the manual explains what to do.
