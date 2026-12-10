# Update System

Kaigen Phantom has a built-in, **user-initiated** update check and download.
There is no telemetry and no automatic background check: nothing touches the
network until the user presses CHECK in Settings.

## What the user sees

Settings → UPDATES:

- `CHECK` fetches the manifest and compares versions.
- `GET` appears when a newer version is available: downloads the binary and
  verifies its SHA-256 before staging it.
- `FOLDER` opens the staging directory so the user can install the file.
- A status label reports `not configured`, `checking...`, `up to date`,
  `0.9.1 available`, `bad manifest`, `check failed`, `saved - install when
  closed` or `download failed / bad hash`.

Updates are never installed automatically. A loaded VST3 cannot be
overwritten on Windows, so installation is: close the DAW, replace the
`.vst3` binary in the plugin bundle, reopen.

Staged files live in
`%APPDATA%\Kaigen\KaigenPhantom\Updates\<version>/`.

## Manifest

Host a static JSON file over HTTPS:

```json
{
  "version": "0.9.1",
  "url": "https://downloads.example.com/KaigenPhantom-0.9.1.vst3",
  "sha256": "<64 hex chars, lowercase>",
  "notes": "Fixes pack import and preset scrolling.",
  "mandatory": false
}
```

Validation rules (`UpdateChecker::parseManifest`):

- `version`, `url` and `sha256` are required;
- `url` must be `https://` (plain HTTP is refused; the checker itself also
  requires an HTTPS manifest URL, except localhost for development);
- `sha256` must be 64 hex characters.

The manifest URL is baked in at build time:

```powershell
cmake -S . -B build -DKAIGEN_UPDATE_MANIFEST_URL=https://downloads.example.com/latest.json
```

For testing without a server, the `KAIGEN_UPDATE_MANIFEST_URL` environment
variable overrides the baked-in value at runtime (e.g. point it at
`http://localhost:8000/latest.json`).

## Security model

| Layer | Purpose |
|---|---|
| HTTPS for manifest + download | Prevents in-transit tampering; the practical trust anchor. |
| CMS signature over the manifest, pinned certificate | `latest.json.sig` is verified in-process against `KAIGEN_UPDATE_SIGNER_THUMBPRINT`; the manifest is parsed from the **verified** content, so a compromised server alone cannot publish an update. |
| SHA-256 from the manifest | A corrupted/partial download can never be staged as installable. |
| Authenticode signature | Release binaries are signed with Kaigen's certificate (`KAIGEN_SIGN_CERT` / `KAIGEN_SIGN_THUMBPRINT`). |

Signing a manifest (certificate private key stays in the store):

```powershell
./tools/sign_update_manifest.ps1 -Manifest latest.json `
    -Thumbprint 7F5984F10AC041F9D435B1E2604A7404C416DCA8
# writes latest.json.sig next to it
```

The pin is compiled in:

```powershell
cmake -S . -B build -DKAIGEN_UPDATE_SIGNER_THUMBPRINT=<sha1>
# empty pin = hash-only checking (no signature required)
```

Limits worth knowing:

- The certificate is **self-signed** (no purchased CA cert). The updater
  deliberately does not require OS chain trust: the pinned thumbprint is the
  trust anchor. Windows will still show the release binaries as untrusted on
  other machines; a CA-issued (ideally EV) certificate is what earns
  SmartScreen reputation for public distribution.
- The private key lives in the developer machine's certificate store and
  must never be committed. See `README.md` → Release signing.

## Cutting a release

1. Bump `project(KaigenPhantom VERSION x.y.z)` in `CMakeLists.txt`.
2. Build and sign: `cmake --build build --config Release` (signing configured).
3. Upload the signed bundle artefact.
4. Compute the hash: `Get-FileHash <file> -Algorithm SHA256`.
5. Write `latest.json` with the version, URL, hash and notes.
6. Sign the manifest: `./tools/sign_update_manifest.ps1 -Manifest latest.json -Thumbprint <sha1>`.
7. Publish `latest.json` **and** `latest.json.sig` together.
8. Keep old manifests/binaries around if you want rollback.

## Roadmap

- One-click install helper that waits for the DAW to exit, swaps the binary
  and relaunches.
- Delta updates / background pre-download (with explicit consent).
