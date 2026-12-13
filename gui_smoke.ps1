# GUI smoke test / screenshot tool.
# Launches xiangqi.exe, optionally clicks, captures the window with PrintWindow,
# then closes the process - all inside one call (windows die when the launching
# shell call ends, so everything must happen here).
#
# Usage:
#   powershell -ExecutionPolicy Bypass -File gui_smoke.ps1                       # initial board
#   powershell -ExecutionPolicy Bypass -File gui_smoke.ps1 -X 718 -Y 303          # click 残局 button, then shot
#   powershell -ExecutionPolicy Bypass -File gui_smoke.ps1 -X 718 -Y 303 -DX 91 -DY 84  # + click dialog button, shot
#   powershell -ExecutionPolicy Bypass -File gui_smoke.ps1 -Keep                  # leave the process running

param(
  [int]$X = -1, [int]$Y = -1,      # click on main window (client coords), -1 = none
  [int]$DX = -1, [int]$DY = -1,    # click on the endgame dialog (client coords), -1 = none
  [string]$Out = "shot.png",
  [string]$DlgOut = "",            # non-empty: also capture the endgame dialog window
  [string]$Clicks = "",            # extra board clicks, "x,y;x,y;" in client coords
  [int]$Delay = 1200,
  [switch]$Keep
)

Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System;
using System.Text;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

public class XQS {
  delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc cb, IntPtr l);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint f);
  [DllImport("user32.dll")] static extern IntPtr SendMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr h, int cmd);
  [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
  public struct RECT { public int L, T, R, B; }

  // Enumerate a window by class name: most reliable handle lookup (MainWindowHandle
  // is sometimes 0 or points at another top-level window).
  public static long ByClass(int pid, string cls) {
    long found = 0;
    EnumWindows((h, l) => {
      uint wp = 0; GetWindowThreadProcessId(h, out wp);
      if (wp != (uint)pid) return true;
      var cn = new StringBuilder(128); GetClassNameW(h, cn, 128);
      if (cn.ToString() == cls && IsWindowVisible(h)) { found = (long)h; return false; }
      return true;
    }, IntPtr.Zero);
    return found;
  }

  public static string State(long hw) {
    IntPtr h = (IntPtr)hw;
    RECT r; GetWindowRect(h, out r);
    RECT c; GetClientRect(h, out c);
    return "rect=" + r.L + "," + r.T + " size=" + (r.R - r.L) + "x" + (r.B - r.T) + " client=" + c.R + "x" + c.B;
  }

  // A minimized window has no drawable surface: restore first, otherwise
  // PrintWindow returns a 199x34 icon-sized bitmap.
  public static void Restore(long hw) {
    IntPtr h = (IntPtr)hw;
    ShowWindow(h, 9);              // SW_RESTORE
    System.Threading.Thread.Sleep(150);
    SetForegroundWindow(h);
    System.Threading.Thread.Sleep(250);
  }

  public static void Click(long hw, int x, int y) {
    IntPtr h = (IntPtr)hw;
    IntPtr lp = (IntPtr)(((y & 0xFFFF) << 16) | (x & 0xFFFF));
    SendMessage(h, 0x0200, IntPtr.Zero, lp);   // WM_MOUSEMOVE
    System.Threading.Thread.Sleep(60);
    SendMessage(h, 0x0201, (IntPtr)1, lp);     // WM_LBUTTONDOWN
    System.Threading.Thread.Sleep(60);
    SendMessage(h, 0x0202, IntPtr.Zero, lp);   // WM_LBUTTONUP
    System.Threading.Thread.Sleep(150);
  }

  public static string Shot(long hw, string path) {
    IntPtr h = (IntPtr)hw;
    RECT r; if (!GetWindowRect(h, out r)) return "norect";
    int w = r.R - r.L, ht = r.B - r.T;
    if (w <= 0 || ht <= 0) return "badrect";
    var bmp = new Bitmap(w, ht);
    var g = Graphics.FromImage(bmp);
    IntPtr hdc = g.GetHdc();
    bool ok = PrintWindow(h, hdc, 2);          // 2 = PW_RENDERFULLCONTENT
    g.ReleaseHdc(hdc); g.Dispose();
    bmp.Save(path, ImageFormat.Png); bmp.Dispose();
    return "shot ok=" + ok + " size=" + w + "x" + ht;
  }
}
"@

$dir = Split-Path -Parent $MyInvocation.MyCommand.Path
$exe = Join-Path $dir "xiangqi.exe"
$p = Start-Process -FilePath $exe -PassThru
Start-Sleep -Milliseconds $Delay

$main = [XQS]::ByClass($p.Id, "XiangQiGame")
if($main -eq 0){ "NO_MAIN_WINDOW"; if(-not $Keep){ $p | Stop-Process -Force }; exit 1 }
"main " + [XQS]::State($main)

[XQS]::Restore($main)
if($X -ge 0 -and $Y -ge 0){ [XQS]::Click($main, $X, $Y); Start-Sleep -Milliseconds 400 }

# Optional: capture the endgame dialog itself before any click dismisses it.
if($DlgOut -ne ""){
  $dlg0 = [XQS]::ByClass($p.Id, "XQEndgameDlg")
  if($dlg0 -eq 0){ "NO_DIALOG(for shot)" } else {
    "dlg " + [XQS]::State($dlg0)
    [XQS]::Shot($dlg0, $DlgOut)
  }
}

if($DX -ge 0 -and $DY -ge 0){
  $dlg = [XQS]::ByClass($p.Id, "XQEndgameDlg")
  if($dlg -eq 0){ "NO_DIALOG" } else {
    [XQS]::Click($dlg, $DX, $DY)
    Start-Sleep -Milliseconds 400
  }
}

# Extra board clicks (select a piece, then its target square).
if($Clicks -ne ""){
  $sep = [string][char]59
  foreach($pair in ($Clicks -split $sep)){
    if($pair -match '^(\d+),(\d+)$'){
      [XQS]::Click($main, [int]$matches[1], [int]$matches[2])
      Start-Sleep -Milliseconds 350
    }
  }
  Start-Sleep -Milliseconds 700
}

# The dialog opens as a separate top-level window; closing it can leave the main
# window minimized, so restore again before capturing.
[XQS]::Restore($main)
"after " + [XQS]::State($main)
[XQS]::Shot($main, $Out)

if(-not $Keep){ $p | Stop-Process -Force }
