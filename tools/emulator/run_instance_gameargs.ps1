# Usage: run_instance.ps1 -Instance <1..4> -Elf <path> -Prefix <png path without number> [-Count 4] [-GapMs 400] [-Settle 6]
# Starts the isolated PCSX2 copy inst<N> (own settings, own memory cards), captures its window Count times,
# then stops only that process. It refuses if that instance is in use. The log is inst<N>\logs\emulog.txt.
param([int]$Instance, [string]$Elf, [string]$Prefix, [int]$Count = 4, [int]$GapMs = 400, [int]$Settle = 6, [string]$GameArgs = "")

$root = Join-Path "D:\_PLATFORMS\PLAYSTATION\PS2DEV\scratch\pcsx2-farm" "inst$Instance"
$exe = Join-Path $root 'pcsx2-qt.exe'
if (-not (Test-Path $exe)) { "No instance $Instance"; exit 3 }

$inUse = Get-Process pcsx2-qt -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe }
if ($inUse) { "Instance $Instance is in use"; exit 2 }

$p = Start-Process $exe -ArgumentList (@("-batch","-nogui","-elf",$Elf) + $(if ($GameArgs) { @("-gameargs",$GameArgs) } else { @() })) -PassThru
Start-Sleep -Seconds $Settle

Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public class FarmShots {
  [StructLayout(LayoutKind.Sequential)] public struct R { public int L, T, Rt, B; }
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out R r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
}
'@
$p.Refresh()
$h = $p.MainWindowHandle
for ($i = 0; $i -lt $Count; $i++)
{
    $r = New-Object FarmShots+R
    [FarmShots]::GetClientRect($h, [ref]$r) | Out-Null
    $bmp = New-Object System.Drawing.Bitmap ($r.Rt - $r.L), ($r.B - $r.T)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $dc = $g.GetHdc()
    [FarmShots]::PrintWindow($h, $dc, 3) | Out-Null
    $g.ReleaseHdc($dc)
    $bmp.Save("$Prefix$i.png")
    $g.Dispose(); $bmp.Dispose()
    Start-Sleep -Milliseconds $GapMs
}
Stop-Process -Id $p.Id -Force
"captured $Count from instance $Instance"
