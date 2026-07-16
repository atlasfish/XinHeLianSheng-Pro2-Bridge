[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Port,
    [int]$ReconnectCount = 100,
    [int]$StatusCount = 1000,
    [int]$ResponseTimeoutSeconds = 5
)

$ErrorActionPreference = "Stop"
$serial = [System.IO.Ports.SerialPort]::new($Port, 115200, [System.IO.Ports.Parity]::None, 8, [System.IO.Ports.StopBits]::One)
$serial.ReadTimeout = 200
$serial.WriteTimeout = 1000
$serial.DtrEnable = $false
$serial.RtsEnable = $false
$serial.Handshake = [System.IO.Ports.Handshake]::None

function Invoke-BoardCommand {
    param([string]$Command, [string]$ExpectedCmd)
    $serial.WriteLine($Command)
    $deadline = (Get-Date).AddSeconds($ResponseTimeoutSeconds)
    while ((Get-Date) -lt $deadline) {
        try { $line = $serial.ReadLine().Trim() } catch [TimeoutException] { continue }
        if ($line -match 'Guru Meditation|StoreProhibited|RTC_SW_CPU_RST|panic.ed') {
            throw "Board crash detected after '$Command': $line"
        }
        if (-not $line.StartsWith('{')) { continue }
        try { $json = $line | ConvertFrom-Json -ErrorAction Stop } catch {
            throw "Malformed JSON after '$Command': $line"
        }
        if ($json.cmd -ne $ExpectedCmd) { continue }
        if (-not $json.ok) { throw "Command '$Command' failed: $line" }
        return $json
    }
    throw "Timed out waiting for '$ExpectedCmd' after '$Command'"
}

try {
    $serial.Open()
    Start-Sleep -Milliseconds 300
    $serial.DiscardInBuffer()
    $deduped = 0
    for ($i = 1; $i -le $ReconnectCount; $i++) {
        $reply = Invoke-BoardCommand "ble reconnect" "ble reconnect"
        if ($reply.deduped -eq $true) { $deduped++ }
    }
    Write-Host "[BLE_STRESS] reconnect_passed=$ReconnectCount deduped=$deduped"
    for ($i = 1; $i -le $StatusCount; $i++) {
        $reply = Invoke-BoardCommand "status lite" "status"
        if ($reply.version -ne "5.9.15") { throw "Unexpected version at status ${i}: $($reply.version)" }
        if (($i % 100) -eq 0) {
            Write-Host "[BLE_STRESS] status_passed=$i state=$($reply.ble) generation=$($reply.ble_operation_generation)"
        }
    }
    Write-Host "[BLE_STRESS] result=passed reconnect=$ReconnectCount status=$StatusCount"
} finally {
    if ($serial.IsOpen) { $serial.Close() }
}
