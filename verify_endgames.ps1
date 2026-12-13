# 残局"棋子位置"截图校验:
#   用 endgame_check.exe boards 取得每局的期望布局(ASCII),
#   再逐局启动 xiangqi.exe → 打开残局弹窗 → 点击该局 → 截图,
#   在截图上按交叉点做圆环取色, 识别每格是红子/黑子/空,
#   与期望布局逐格比对, 输出 PASS/FAIL。
#
# 用法: powershell -ExecutionPolicy Bypass -File verify_endgames.ps1
# 依赖: 同目录下 xiangqi.exe、endgame_check.exe、gui_smoke.ps1; 默认客户区 900x640。

Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System; using System.Text; using System.Drawing; using System.Runtime.InteropServices;
public class XQV {
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  public struct RECT { public int L, T, R, B; }
  public static string Size(IntPtr h){ RECT r; GetWindowRect(h, out r); return (r.R-r.L)+"x"+(r.B-r.T); }
}
"@

$dir = Split-Path -Parent $MyInvocation.MyCommand.Path
$check = Join-Path $dir "endgame_check.exe"

# ---- 期望布局 ----
$dump = & $check boards
$expected = @()
$cur = $null
foreach($ln in $dump){
  if($ln -match '^\[\d+\]\s*(.*)$'){
    if($cur) { $expected += $cur }
    $cur = @{ name=$matches[1]; rows=@() }
  } elseif($cur -and $ln -match '^[.KAEHRCPkaehrcp]{9}$'){
    $cur.rows += $ln
  }
}
if($cur) { $expected += $cur }
"读到 $($expected.Count) 局期望布局"
if($expected.Count -eq 0){ "FAIL: 无法读取期望布局"; exit 1 }

# 弹窗按钮中心坐标(与 app.cpp 中 egItemRect 一致)
$EGC_BW=118; $EGC_BH=38; $EGC_GX=12; $EGC_GY=10; $EGC_Y0=62; $COLS=3; $MX=16
function ItemXY($i, $n){
  $rows = [math]::Ceiling($n/$COLS)
  $row = [math]::Floor($i/$COLS); $col = $i % $COLS
  $inRow = if($row -eq $rows-1){ $n - $row*$COLS } else { $COLS }
  $sx = $MX + (($COLS-$inRow)*($EGC_BW+$EGC_GX))/2
  return @(($sx + $col*($EGC_BW+$EGC_GX) + $EGC_BW/2 - 1), ($EGC_Y0 + $row*($EGC_BH+$EGC_GY) + $EGC_BH/2 - 1))
}

# ---- 截图取色: 识别交叉点上的棋子(红/黑) ----
function DetectGrid($png){
  $bmp = [System.Drawing.Bitmap]::FromFile($png)
  try {
    $X0=68; $Y0=59; $CELL=58; $ox=9; $oy=31
    $grid = @()
    for($r=0;$r -lt 10;$r++){
      $line = ""
      for($c=0;$c -lt 9;$c++){
        $px = $X0+$c*$CELL+$ox; $py = $Y0+$r*$CELL+$oy
        $nb=0; $nr=0; $n=0
        for($a=0;$a -lt 360;$a+=5){
          $rad=[math]::PI*$a/180
          foreach($rr in 19,21,23,25){
            $x=[int]($px+$rr*[math]::Cos($rad)); $y=[int]($py+$rr*[math]::Sin($rad))
            if($x -lt 0 -or $y -lt 0 -or $x -ge $bmp.Width -or $y -ge $bmp.Height){ continue }
            $cc=$bmp.GetPixel($x,$y); $n++
            if($cc.R -lt 150 -and $cc.G -lt 150 -and $cc.B -lt 170 -and ($cc.R-$cc.B) -lt 40){ $nb++ }
            if($cc.R -gt 125 -and $cc.G -lt 115 -and ($cc.R-$cc.G) -gt 55){ $nr++ }
          }
        }
        if($nb/$n -gt 0.5){ $line += "B" }
        elseif($nr/$n -gt 0.3){ $line += "R" }
        else { $line += "." }
      }
      $grid += ,$line
    }
    return ,$grid
  } finally { $bmp.Dispose() }
}

$pass=0; $fail=0
for($i=0;$i -lt $expected.Count;$i++){
  $xy = ItemXY $i $expected.Count
  $out = Join-Path $env:TEMP ("xq_eg_verify_{0}.png" -f $i)
  if(Test-Path $out){ Remove-Item $out -Force }
  & "$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File (Join-Path $dir "gui_smoke.ps1") -X 718 -Y 303 -DX $xy[0] -DY $xy[1] -Out $out -Delay 1400 | Out-Null
  if(-not (Test-Path $out)){ "  [ {0}] {1}: FAIL(无截图)" -f $i,$expected[$i].name; $fail++; continue }

  $grid = DetectGrid $out
  $exp = $expected[$i].rows
  $diffs = @(); $cnt=0; $cntExp=0
  for($r=0;$r -lt 10;$r++){
    for($c=0;$c -lt 9;$c++){
      $ch = $exp[$r][$c]
      $want = if($ch -eq '.'){'.'} elseif($ch -cmatch '[A-Z]'){'R'} else {'B'}
      $got = $grid[$r][$c]
      if($want -ne '.'){ $cntExp++ }
      if($got -ne '.'){ $cnt++ }
      if($want -ne $got){ $diffs += "({0},{1}) 期望{2} 实际{3}" -f $r,$c,$want,$got }
    }
  }
  if($diffs.Count -eq 0 -and $cnt -eq $cntExp){
    "  [{0,2}] {1,-10} 棋子 {2} 枚 位置与阵营全部一致 -> PASS" -f $i,$expected[$i].name,$cnt
    $pass++
  } else {
    "  [{0,2}] {1,-10} 差异 {2} 处 -> FAIL" -f $i,$expected[$i].name,$diffs.Count
    $diffs | Select-Object -First 5 | ForEach-Object { "        $_" }
    if($cnt -ne $cntExp){ "        棋子数 期望{0} 实际{1}" -f $cntExp,$cnt }
    $fail++
  }
}
"== 截图校验结果: {0} 局通过, {1} 局失败 ==" -f $pass,$fail
exit ($(if($fail){1}else{0}))
