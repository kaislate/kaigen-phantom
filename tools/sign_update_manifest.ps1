<#
.SYNOPSIS
    Signs an update manifest with Kaigen's code-signing certificate.

.DESCRIPTION
    Produces an opaque CMS/PKCS#7 signature (<manifest>.sig) that the plugin
    verifies against its pinned certificate thumbprint before trusting a
    manifest. The certificate's private key stays in the Windows certificate
    store; only the signature is written out.

.PARAMETER Manifest
    Path to the manifest JSON (e.g. latest.json).

.PARAMETER Thumbprint
    SHA-1 thumbprint of the code-signing certificate in CurrentUser\My.

.PARAMETER Out
    Signature output path. Defaults to <manifest>.sig.

.EXAMPLE
    ./tools/sign_update_manifest.ps1 -Manifest latest.json -Thumbprint 7F5984F10AC041F9D435B1E2604A7404C416DCA8
#>
param(
    [Parameter(Mandatory)] [string]$Manifest,
    [Parameter(Mandatory)] [string]$Thumbprint,
    [string]$Out
)

$ErrorActionPreference = 'Stop'

$path = (Resolve-Path $Manifest).Path
if (-not $Out) { $Out = $path + '.sig' }

$cert = Get-ChildItem "Cert:\CurrentUser\My\$Thumbprint" -ErrorAction SilentlyContinue
if (-not $cert) { throw "certificate $Thumbprint not found in CurrentUser\My" }

$content     = [IO.File]::ReadAllBytes($path)
$contentInfo = New-Object System.Security.Cryptography.Pkcs.ContentInfo (, $content)
$cms         = New-Object System.Security.Cryptography.Pkcs.SignedCms $contentInfo
$signer      = New-Object System.Security.Cryptography.Pkcs.CmsSigner $cert

# SHA-256 digest, include only the signer's certificate (the plugin resolves it
# from the message). The signature is opaque: the signed content travels in it.
$signer.DigestAlgorithm = New-Object System.Security.Cryptography.Oid '2.16.840.1.101.3.4.2.1'
$signer.IncludeOption   = [System.Security.Cryptography.X509Certificates.X509IncludeOption]::EndCertOnly

$cms.ComputeSignature($signer)
[IO.File]::WriteAllBytes($Out, $cms.Encode())

Write-Host "signed $path -> $Out"
