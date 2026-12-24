# WSM One-Click Guest Provisioner
# Uses the locally built reims-ctl to fetch macOS directly from Apple's servers
# (no proprietary Apple binaries are redistributed with WSM) into <WSM root>\runtime,
# and optionally deploys wsm-guest-agent into the running guest over SSH.
# The WSM root is this script's parent folder, or $env:WSM_ROOT when set (#189), the same
# way build-reims-vgpu.ps1 finds it: wsmd runs this script from the installed root, which
# is only F:\WSM on the original developer's PC.
param(
    [string]$VmName = "wsm-default",
    [string]$MacOsVersion = "tahoe",
    [switch]$DeployAgent,
    [string]$GuestUser = "user",
    [int]$SshPort = 2222
)

$ErrorActionPreference = 'Stop'
$WsmRoot = if ($env:WSM_ROOT) { $env:WSM_ROOT } else { (Resolve-Path (Join-Path $PSScriptRoot '..')).Path }
$WsmRoot = $WsmRoot.TrimEnd('\')
if (Test-Path "$WsmRoot\env.ps1") { . "$WsmRoot\env.ps1" }

if ($DeployAgent) {
    Write-Host "==> Deploying wsm-guest-agent to guest ($GuestUser@127.0.0.1:$SshPort)..."
    scp -P $SshPort -o StrictHostKeyChecking=no `
        "$WsmRoot\src\wsm-guest-agent\wsm_guest_agent.m" `
        "$WsmRoot\src\wsm-guest-agent\com.wsm.guestagent.plist" `
        "$WsmRoot\src\wsm-guest-agent\install-in-guest.sh" `
        "${GuestUser}@127.0.0.1:/tmp/"
    ssh -p $SshPort -o StrictHostKeyChecking=no "${GuestUser}@127.0.0.1" "chmod +x /tmp/install-in-guest.sh && /tmp/install-in-guest.sh"
    Write-Host "==> Guest agent deployed and running!"
    exit 0
}

$reimsCtl = Get-Command reims-ctl -ErrorAction SilentlyContinue
if (-not $reimsCtl) {
    $candidate = "$WsmRoot\cache\cargo\bin\reims-ctl.exe"
    if (Test-Path $candidate) { $reimsCtl = $candidate }
    else { throw "reims-ctl.exe not found yet. Wait for build-reims-vgpu.ps1 to finish." }
}

$env:XDG_DATA_HOME = "$WsmRoot\runtime"
Write-Host "==> Provisioning macOS ($MacOsVersion) VM '$VmName' into $WsmRoot\runtime via reims-ctl..."
& $reimsCtl create $VmName --macos $MacOsVersion --start
