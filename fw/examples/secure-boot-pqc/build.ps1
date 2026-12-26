# Copyright (c) 2026 A Blue Thing In The Cloud S.L.U.
# SPDX-License-Identifier: LicenseRef-ABTC-Proprietary
# Run in the nRF Connect SDK 3.3.0 PowerShell terminal from any directory.
[CmdletBinding()]
param(
    [string] $Board = 'glaz_big/nrf54l15/cpuapp',
    [string] $Lab = "$HOME\.glaz-pqc"
)
$ErrorActionPreference = 'Stop'
$env:GLAZ_PQC_HOME = (Resolve-Path $Lab).Path
$dest = Join-Path $Lab 'build'
if (Test-Path $dest) {
    throw "Choose a fresh build directory by moving the previous $dest aside."
}
west build --sysbuild -b $Board -d $dest $PSScriptRoot
if ($LASTEXITCODE -ne 0) { throw 'NCS build failed' }
