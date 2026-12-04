# WSM Security Audit

Audit date: 2026-12-04
Repository revision audited: `cf6776aa72c6c5773272f82fec05b21aa10141cf`
Snyk CLI: `1.1307.0`
Snyk organization: `kernferm`

## Scope and method

This audit used Snyk Code for static application security testing, Snyk unmanaged scanning for C/C++ dependencies, and Snyk Open Source manifest discovery. Source inspection was used to validate Snyk results and the seven preliminary concerns in the audit request.

WSM was not launched, installed, built, or executed. No repository script, installer, binary, application, VM, or macOS environment was run. No finding was ignored, suppressed, or whitelisted.

Commands used:

```text
snyk code test --severity-threshold=low --json-file-output=<report>
snyk test --unmanaged --severity-threshold=low --json-file-output=<report>
snyk test --all-projects --severity-threshold=low --json-file-output=<report>
```

The last command returned `SNYK-CLI-0008` because this CMake-only repository contains no Snyk-supported dependency manifest. CMake files are not Snyk Open Source manifests. No package manager was invoked.

## Snyk results

| Scan | Critical | High | Medium | Low | Result |
|---|---:|---:|---:|---:|---|
| Initial Snyk Code | 0 | 0 | 86 | 24 | 110 open findings |
| Initial unmanaged C/C++ | 0 | 0 | 0 | 0 | No vulnerable unmanaged package detected |
| Initial supported manifests | N/A | N/A | N/A | N/A | No supported manifest (`SNYK-CLI-0008`) |
| Final Snyk Code | 0 | 0 | 89 | 24 | 113 open findings |
| Final unmanaged C/C++ | 0 | 0 | 0 | 0 | No vulnerable unmanaged package detected |
| Final supported manifests | N/A | N/A | N/A | N/A | No supported manifest (`SNYK-CLI-0008`) |

The final Snyk Code total is three higher than the baseline. The setup DOM-XSS finding cleared. Compared with the previous remediation scan, this scan adds one medium path finding on the API token file permission check. The token path is a fixed filename beneath the configured WSM root. See the inventory for the associated trust boundary.

JSON evidence is retained locally. The published repository excludes raw Snyk exports because they can contain workstation paths and source fragments.

- `snyk-reports/initial-code.json`
- `snyk-reports/initial-unmanaged.json`
- `snyk-reports/final-code.json`
- `snyk-reports/final-unmanaged.json`

No CVE was reported. Snyk Code findings use CWE classifications, and the unmanaged scan identified no package from which a CVE could be derived.

## Confirmed vulnerabilities and remediation

### Local API authentication and cross-origin access

Status: confirmed and remediated.
Affected code before remediation: `src/wsm-runtime/src/wsmd.cpp:63-96,169-180,881-984`; `src/wsm-manager/app.js:19-24`; `src/wsm-manager/setup.js:11`.

The daemon accepted unauthenticated state-changing requests on loopback and returned `Access-Control-Allow-Origin: *`. A hostile website could send localhost requests, and permissive CORS could expose responses.

Remediation:

- A per-install 256-bit token is generated and stored under the runtime configuration directory.
- The configuration directory and token receive a protected DACL restricted to the current Windows account.
- Every `/api/` request now requires `X-WSM-Token`, compared without an early exit.
- The native Manager adds the token as a WebView2 request header only for the exact loopback API endpoint while displaying a Manager document. The HTML and JavaScript contain no credential. Setup requests and app icon image requests use the same native header path.
- The daemon uses a new token file to invalidate credentials previously sent in HTML. It applies the directory ACL before generating the replacement and checks that it was saved successfully.
- The native app launcher reads the same protected token and authenticates its requests.
- `Host` and `Origin` are validated; CORS is restricted to `http://127.0.0.1:17421`.
- CSP, `nosniff`, no-referrer, and no-store headers were added.
- HTTP bodies are limited to 128 KiB and malformed/oversized content lengths are rejected.

Residual boundary: processes running as the same Windows user can read the protected token file. The clients rely on the Windows account and the expected loopback listener as trust boundaries. Loopback HTTP does not authenticate the daemon to the client. The native Manager and shortcut launcher are authenticated clients. A standalone browser can load the UI shell, but requires separate authentication to call the API.

### DOM-based XSS (CWE-79)

Status: confirmed and remediated.
Initial Snyk location: `src/wsm-manager/setup.js:98`.

Setup-plan data from the local API was interpolated into `innerHTML`. The affected fields are now placed into fixed DOM nodes with `textContent`. The final Snyk scan no longer reports this finding.

### Plaintext credential storage

Status: confirmed and remediated for persistent host storage.
Affected code before remediation: `src/wsm-runtime/src/provisioner.cpp:690-716`; `src/wsm-runtime/src/runtime_password.cpp:61-123`.

The macOS runtime password and pending replacement password were persisted as plaintext. They are now encrypted with Windows DPAPI (`CryptProtectData`, UI disabled), bound to the current Windows account, and protected by a current-user-only DACL. Existing plaintext files are migrated transparently after a successful read. Pending password transactions are encrypted before they are flushed to disk.

The offline provisioning payload still contains a short-lived plaintext password because macOS Recovery must consume it. It is created only for provisioning and the existing cleanup removes the payload after the offline step. macOS automatic login also inherently requires `/etc/kcpassword`, which is reversible obfuscation rather than encryption; this is an operating-system design limitation.

### Disabled SSH host-key verification

Status: confirmed and remediated with trust-on-first-use.
Affected code before remediation: `scripts/provision-guest.ps1:18,23`; `provisioner.cpp:834,844,860,992`; `runtime_password.cpp:39`; `window_streamer.cpp:250,302`.

All production SSH/SCP calls previously used `StrictHostKeyChecking=no` and discarded known hosts. They now use `StrictHostKeyChecking=accept-new` with a protected, per-install `known_hosts` file. A changed host key is rejected after first contact. The developer provisioning script was changed to `accept-new` as well.

Residual boundary: first contact uses SSH trust-on-first-use. Fully eliminating that residual would require provisioning a stable guest host key before first boot and coordinating it with macOS sshd, which cannot be safely introduced without integration testing.

### Integer overflow and denial of service (CWE-190)

Status: confirmed at unbounded image/request allocations; remediated. Other arithmetic findings are residual Snyk false positives described later.

Remediation:

- PPM dimensions are restricted to 1..8192, maximum color value is validated, and multiplication is checked against `SIZE_MAX` before allocations in `provisioner.cpp` and `window_streamer.cpp`.
- Local API request and body limits were added.
- WebDAV now caps header count/bytes, validates numeric lengths, and limits both fixed and chunked bodies to 64 GiB.
- WebDAV already limits concurrent clients to 32; that behavior was retained.

Large authorized WebDAV writes can still consume substantial disk space. A smaller universal cap would break legitimate large-file sharing, so administrators should disable sharing when it is not needed.

### Bundle identifier path safety (CWE-23)

Status: confirmed and remediated.

Bundle IDs loaded from app metadata and the registry are used in icon paths and deletion operations. IDs are now limited to 255 characters, reject dot traversal, and permit only alphanumeric characters, period, hyphen, and underscore. Invalid persisted entries are not loaded, invalid imported identifiers are rejected, and invalid sync entries are not inserted.

### WebDAV token protection

Status: hardened.

The share remains loopback-bound and bearer-path authenticated. New share tokens are now 256-bit hex values rather than 128-bit values, token files are current-user-only, and sharing is disabled if permissions cannot be secured.

## Preliminary concern validation

| Concern | Validation | Outcome |
|---|---|---|
| Missing local API authentication | Confirmed | Token authentication, host/origin checks, and authenticated native/UI clients added |
| Overly permissive CORS | Confirmed | Wildcard removed; exact manager origin only |
| Disabled SSH host-key verification | Confirmed | Per-install protected known-hosts file and `accept-new` added |
| Plaintext credential storage | Confirmed | Persistent secrets moved to DPAPI; transient provisioning limitation documented |
| Unrestricted passwordless sudo | Confirmed | Remains; see residual risks |
| Excessive host filesystem exposure through WebDAV | Confirmed as intentional all-drive behavior | Token/ACL/request hardening added; exposure remains for compatibility |
| Potential denial of service | Confirmed | API/image/WebDAV bounds added; authorized large writes remain a residual risk |

## Final Snyk finding inventory and disposition

The following groups cover every one of the 113 final findings. Repeated lines are multiple Snyk dataflow paths to the same sink.

| CWE / Snyk rule | Final locations | Flows | Disposition |
|---|---|---:|---|
| CWE-94 `cpp/CodeInjection` | `wsmd.cpp:1090` | 1 | Residual false positive/trust boundary: `LoadLibraryA` receives the fixed `libusb-1.0.dll` path under the selected WSM runtime. It is not remotely supplied. A same-user process able to replace installation files already has same-user code execution. Signature/hash pinning needs a release artifact manifest not present in this repository. |
| CWE-78 `cpp/CommandInjection` | `app_registry.cpp:292`; `wsm_cli.cpp:203,225`; `wsmd.cpp:423` | 4 | Residual false positives. 7-Zip uses a fixed `lpApplicationName` and no shell; Windows paths cannot contain quote characters. CLI arguments at 203/225 are intentional import/open file paths and reach that same fixed executable. The provisioning command is assembled from fixed tools and Windows paths, which cannot contain the shell-breaking quote character. |
| CWE-78 test | `tests/wsm_recovery_script_tests.cpp:11` | 1 | Test harness only. The executable path is the explicit harness argument and Windows disallows quotes in filenames. It does not process application/runtime input. |
| CWE-190 `cpp/IntegerOverflow` | `provisioner.cpp:254,260,290,327,430,435,561,566,575,799,898,902,1080,1281` | 18 | Screen dimensions now pass checked bounds at `screen_dump`; downstream recognizer arithmetic remains tainted because Snyk does not propagate that validation. Other sites operate on fixed templates, bounded screen coordinates, or elapsed-time counters. |
| CWE-190 `cpp/IntegerOverflow` | `window_streamer.cpp:698,1169,1170,1179,1193,1194,1204,1207,1208,1209,1234,1236` | 18 | Frame dimensions are bounded and allocation multiplication is checked. Crop coordinates are clipped to the validated frame before indexing. Snyk continues to taint derived geometry. |
| CWE-190 `cpp/IntegerOverflow` | `wsmd.cpp:93,94,100,153,688,794,903,1510` | 9 | HTTP indexes are checked against found delimiters and a 256 KiB request cap. Remaining sites use bounded resource/state values. Snyk does not model the guards. |
| CWE-190 `cpp/IntegerOverflow` | `wsm_cli.cpp:90,264` | 3 | CLI parsing/string operations, not memory-size arithmetic. Inputs are explicit local operator arguments. |
| CWE-190 `cpp/IntegerOverflow` | `wsm_manager_launcher.cpp:291` | 1 | Snyk taints DPAPI-decrypted password length; runtime password validation caps it at 128 bytes before use. |
| CWE-190 test | `tests/wsm_app_sync_tests.cpp:186,189,197,198,207,339,342` | 15 | Test fixture arithmetic. Normal fixtures have fixed asserted dimensions (160x90 or 960x540); not reachable in WSM production. |
| CWE-23 `cpp/PT` | `app_registry.cpp:63,132,161,361,368` | 5 | User-selected import path or canonical WSM-owned staging path. Bundle identifiers used below staging are now strictly validated. Arbitrary user-selected paths are required CLI/UI functionality, not traversal across an authorization boundary. |
| CWE-23 `cpp/PT` | `wsm_cli.cpp:59,113,177,203,209,225,230,278,282` | 9 | The CLI explicitly accepts input/output paths for inspect, import, open, screenshot, and development commands. Restricting them to WSM directories would remove documented functionality. Registry-derived icon IDs are validated. |
| CWE-23 `cpp/PT` | `wsmd.cpp:59,244,245,300,570,602,607,699,804,808,829,864,878,1129,1149,1184,1220,1302,1303,1366,1438,1492,1493,1536` | 24 | Paths derive from the configured WSM root or fixed subpaths. The root is selected by the same Windows user and is not remote request data. App icon deletion uses validated IDs. UI static-file routing rejects `..` and backslashes. The token-file accesses use a fixed filename and depend on the Windows ACL and trust in the configured storage root. |
| CWE-23 `cpp/PT` | `wsm_manager_launcher.cpp:291`; `local_api_security.hpp:17` | 2 | Fixed credential/token filenames under the configured WSM root. Root selection is a same-user configuration boundary and both files receive protected ACLs. |
| CWE-23 test | `tests/wsm_app_sync_tests.cpp:335` | 1 | Optional developer fixture directory supplied by an environment variable; test-only and intentionally configurable. |
| CWE-20 `javascript/InsufficientPostmessageValidation` | `app.js:4,349` | 2 | WebView2's `window.chrome.webview` channel is native-host-to-page messaging, not browser `window.postMessage`; it has no attacker-selectable target origin API. The handler now rejects a mismatched origin when supplied and rejects non-object payloads. Snyk models this WebView2 API as browser postMessage. |

No final CWE-79 finding remains.

## Residual manually identified risks

### Passwordless sudo in the guest

`src/wsm-guest/provision/wsm-offline-setup.sh:53-56` grants `wsm ALL=(ALL) NOPASSWD: ALL`. This means any application running as the `wsm` guest user can become guest root. It is a significant guest privilege-boundary weakness.

It was not narrowed in this patch because WSM currently performs broad system maintenance, package installation, application removal, service control, shutdown, and account changes through that same interactive account. A safe fix requires a separate non-interactive service account plus a small, root-owned, authenticated RPC/helper interface. A sudoers command allowlist alone is not sufficient: allowing package installers, shells, file-copy/move, or broad deletion still permits escalation. That architectural change requires runtime and macOS integration testing prohibited by this audit.

### All-drive WebDAV exposure

`webdav_server.cpp:205-238,432-617` intentionally maps every fixed/removable Windows drive read-write into the guest. Any process inside the guest that learns the mounted URL can access files available to the Windows user.

The server is loopback-only, uses a protected 256-bit token, can be disabled, filters several Windows system names, and now has parser limits. A full resolution requires a product decision and UI for explicit directory allowlisting. Changing the default to a narrow folder would break the documented Windows-drive sharing behavior.

### SSH first-use trust

`accept-new` prevents silent key changes but cannot authenticate the very first guest connection. Pre-provisioned guest host keys would eliminate this residual risk.

## Continuous security workflow

`.github/workflows/snyk-security.yml` provides:

- Snyk Code, unmanaged C/C++, and conditional supported-manifest scans.
- Push, pull request, weekly Monday schedule, and manual triggers.
- `SNYK_TOKEN` repository-secret authentication.
- `contents: read` as the only GitHub token permission.
- Immutable SHA pins for checkout and the Snyk setup action.
- Low-severity thresholds and a final gate that fails if any scan fails or finds a vulnerability.
- No build, test, install, or WSM execution step.

GitHub does not expose repository secrets to pull requests from forks. Such fork runs will fail the explicit token check rather than expose a credential. Maintainers should run the workflow on a trusted branch after reviewing an external contribution.

## Modified files

- `.github/workflows/snyk-security.yml`
- `SECURITY-AUDIT.md`
- `scripts/provision-guest.ps1`
- `src/wsm-manager/app.js`
- `src/wsm-manager/setup.js`
- `src/wsm-runtime/CMakeLists.txt`
- `src/wsm-runtime/include/wsm/local_api_security.hpp`
- `src/wsm-runtime/include/wsm/protected_secret.hpp`
- `src/wsm-runtime/include/wsm/ssh_tools.hpp`
- `src/wsm-runtime/src/app_registry.cpp`
- `src/wsm-runtime/src/provisioner.cpp`
- `src/wsm-runtime/src/runtime_password.cpp`
- `src/wsm-runtime/src/webdav_server.cpp`
- `src/wsm-runtime/src/window_streamer.cpp`
- `src/wsm-runtime/src/wsm_app_launcher.cpp`
- `src/wsm-runtime/src/wsm_manager_launcher.cpp`
- `src/wsm-runtime/src/wsmd.cpp`
- `.gitignore`
- Local scan outputs under `snyk-reports/`

## Verification and limitations

Completed:

- Initial and final Snyk Code scans at all severities.
- Initial and final unmanaged C/C++ scans.
- Supported-manifest discovery.
- Static source review of all Snyk groups and preliminary concerns.
- `git diff --check` (passed).
- Static search confirmed no remaining `StrictHostKeyChecking=no`, `UserKnownHostsFile=NUL`, or wildcard CORS setting.

Not performed by design:

- Compilation, linking, unit tests, integration tests, installers, application launch, VM launch, or macOS validation.
- Runtime validation of WebView2 request-header injection and app icon requests, DPAPI migration, SSH first-contact behavior, WebDAV interoperability, or sudo redesign.
- Dynamic analysis, fuzzing, secret scanning, container scanning, IaC scanning, malware analysis, or manual binary dependency analysis.

Snyk reporting zero vulnerabilities in a scan would not establish that the repository is completely secure. In this audit Snyk does not report zero, and the documented guest sudo/WebDAV trust risks remain important even though Snyk Code does not identify them.

## Recommendations

1. Design a separate guest service identity and narrow privileged helper to remove `NOPASSWD: ALL` from the interactive app account.
2. Add an explicit host-directory allowlist and default-deny sharing UI for WebDAV.
3. Provision and pin the guest SSH host public key before first connection.
4. Perform a Windows build and test pass in a separate, explicitly authorized verification task before release.
5. Add focused tests for API token rejection, origin/host rejection, DPAPI legacy migration, hostile PPM dimensions, invalid bundle IDs, and oversized WebDAV requests.
6. Review the 113 Snyk residual findings periodically as Snyk's C++/WebView2 dataflow modeling improves. Do not suppress them without revalidation.
