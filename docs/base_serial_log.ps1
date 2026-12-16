# Logs the base station's USB serial output with timestamps and asks for "status" every 5 s.
# Usage: powershell -File docs\base_serial_log.ps1 -Port COM11 -Out C:\temp\base_serial.txt
# (keep -Out outside OneDrive: sync can lock the file)
param([string]$Port = "COM11", [string]$Out = "base_serial.txt")
$fs = New-Object System.IO.FileStream($Out, [System.IO.FileMode]::Append, [System.IO.FileAccess]::Write, [System.IO.FileShare]::ReadWrite)
$w = New-Object System.IO.StreamWriter($fs)
$w.AutoFlush = $true
$p = New-Object System.IO.Ports.SerialPort $Port, 115200
$p.DtrEnable = $true
$p.Open()
$buf = ""
$next = [DateTime]::Now
while ($true) {
  try { $buf += $p.ReadExisting() } catch { $w.WriteLine(("{0:HH:mm:ss.fff} READ ERROR {1}" -f [DateTime]::Now, $_)); Start-Sleep 1; continue }
  while (($i = $buf.IndexOf("`n")) -ge 0) {
    $line = $buf.Substring(0, $i).TrimEnd("`r")
    $buf = $buf.Substring($i + 1)
    $w.WriteLine(("{0:HH:mm:ss.fff} {1}" -f [DateTime]::Now, $line))
  }
  if ([DateTime]::Now -ge $next) { $p.WriteLine("status"); $next = [DateTime]::Now.AddSeconds(5) }
  Start-Sleep -Milliseconds 100
}
