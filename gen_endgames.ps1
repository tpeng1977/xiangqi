# 由 ASCII 棋盘程序生成 endgames.hpp（不手抄数组）。
#
# 每局 ASCII 10 行 × 9 列, 与 dumpBoard 互逆。生成前逐格预检:
#   行长度、黑/红象是否落在 7 个合法象位、士是否在九宫 5 个斜线点、将帅是否在九宫。
# 前 10 局是常规"连照杀"残局; 后 4 局是"惊险局": 红方每一步都必须将军,
# 一旦走静着(不将军), 黑方的车/卒立刻构成杀棋 —— 由 eg_danger.exe 机器验证。
$ErrorActionPreference = 'Stop'
$d = $PSScriptRoot
Set-Location $d

$data = @(
    @{ n='双车错';   deep=7;  rows=@('....k....','.........','e..a.aR..','.........','......e..','.R.......','.........','.........','.........','...K.....') },
    @{ n='卧槽马';   deep=9;  rows=@('..eakaH..','.........','.........','.........','......e..','...R.....','.........','.........','.........','...K.....') },
    @{ n='三子归边'; deep=9;  rows=@('..e.k.e..','.....H...','...a.a...','R........','.........','C........','.........','.........','.........','...K.....') },
    @{ n='双马饮泉'; deep=7;  rows=@('..eakaH..','.........','e........','.........','.....C...','......H..','.........','.........','.........','...K.....') },
    @{ n='车马争先'; deep=9;  rows=@('..eakaR..','.........','e........','.........','.....H...','......R..','.........','.........','.........','...K.....') },
    @{ n='车双马';   deep=11; rows=@('..e.k...H','.........','e..a.a...','....H....','.........','.......R.','.........','.........','.........','...K.....') },
    @{ n='炮镇中宫'; deep=7;  rows=@('..ek.C.R.','....a....','....ea...','.........','......C..','.........','.........','.........','.........','.....K...') },
    @{ n='车炮兵';   deep=7;  rows=@('C.eakae..','...P.....','.........','.........','.........','..R......','.........','.........','.........','...K.....') },
    @{ n='四子联攻'; deep=11; rows=@('..eaka...','.....R...','e........','.....C...','......H..','....H....','.........','.........','.........','...K.....') },
    @{ n='车马炮';   deep=9;  rows=@('..ek....H','....a....','....ea...','.........','..R....C.','.........','.........','.........','.........','.....K...') },

    # ---- 以下 4 局为"惊险局"(danger): 黑车随时可进底线闷杀红帅, 红方不将军就死 ----
    @{ n='背水一战'; deep=13; danger=$true; rows=@('..eakaR..','.....H...','.........','.........','....C.e..','.........','.........','r........','....p....','...K.....') },
    @{ n='一线生机'; deep=9;  danger=$true; rows=@('..eaka..R','.........','........H','......H..','......e..','.........','.........','.......r.','....p....','...K.....') },
    @{ n='刀锋边缘'; deep=11; danger=$true; rows=@('..eakaR..','........H','.........','.......H.','......e..','.........','.........','r........','....p....','...K.....') },
    @{ n='绝处逢生'; deep=7;  danger=$true; rows=@('..eaka...','.......H.','......R..','.........','...C..e..','.........','.........','r........','....p....','...K.....') }
)

$legalBlk = @('0,2','0,6','2,0','2,4','2,8','4,2','4,6')
$legalRed = @('9,2','9,6','7,0','7,4','7,8','5,2','5,6')
$errs = 0
foreach ($g in $data) {
    for ($r = 0; $r -lt 10; $r++) {
        $row = $g.rows[$r]
        if ($row.Length -ne 9) { "第 $($g.n) 行$r 长度错"; $errs++; continue }
        for ($c = 0; $c -lt 9; $c++) {
            $ch = [string]$row[$c]
            $rc = "$r,$c"
            if ($ch -ceq 'e' -and $legalBlk -notcontains $rc) { "第 $($g.n) 黑象不可能点($r,$c)"; $errs++ }
            if ($ch -ceq 'E' -and $legalRed -notcontains $rc) { "第 $($g.n) 红象不可能点($r,$c)"; $errs++ }
            if ($ch -ceq 'a') {
                $ok = ((($r -eq 0 -or $r -eq 2) -and ($c -eq 3 -or $c -eq 5)) -or ($r -eq 1 -and $c -eq 4))
                if (-not $ok) { "第 $($g.n) 黑士非法点($r,$c)"; $errs++ }
            }
            if ($ch -ceq 'A') {
                $ok = ((($r -eq 7 -or $r -eq 9) -and ($c -eq 3 -or $c -eq 5)) -or ($r -eq 8 -and $c -eq 4))
                if (-not $ok) { "第 $($g.n) 红士非法点($r,$c)"; $errs++ }
            }
            if ($ch -ceq 'k' -and -not ($r -le 2 -and $c -ge 3 -and $c -le 5)) { "第 $($g.n) 黑将出宫($r,$c)"; $errs++ }
            if ($ch -ceq 'K' -and -not ($r -ge 7 -and $c -ge 3 -and $c -le 5)) { "第 $($g.n) 红帅出宫($r,$c)"; $errs++ }
            if ($ch -ceq 'p' -and ($r -lt 3 -or $r -gt 9)) { "第 $($g.n) 黑卒越界($r,$c)"; $errs++ }
            if ($ch -ceq 'P' -and ($r -lt 0 -or $r -gt 6)) { "第 $($g.n) 红兵越界($r,$c)"; $errs++ }
        }
    }
}
"预检错误: $errs"
if ($errs -ne 0) { exit 1 }

function Map-Piece([string]$ch) {
    switch -CaseSensitive ($ch) {
        'K' { return 1 }  'k' { return -1 }
        'A' { return 2 }  'a' { return -2 }
        'E' { return 3 }  'e' { return -3 }
        'H' { return 4 }  'h' { return -4 }
        'R' { return 5 }  'r' { return -5 }
        'C' { return 6 }  'c' { return -6 }
        'P' { return 7 }  'p' { return -7 }
        default { return 0 }
    }
}

$sb = New-Object System.Text.StringBuilder
[void]$sb.AppendLine('// 经典残局练习局面(红先)。')
[void]$sb.AppendLine('//')
[void]$sb.AppendLine('// 坐标: r 行 0..9(上黑下红), c 列 0..8(左→右); 数组索引 = r*9+c。')
[void]$sb.AppendLine('// 棋子值: 红正黑负(EMPTY=0,KING=1,ADVISOR=2,ELEPHANT=3,HORSE=4,ROOK=5,CANNON=6,PAWN=7)。')
[void]$sb.AppendLine('//')
[void]$sb.AppendLine('// 每局都由 endgame_check.exe / eg_solve.exe / eg_danger.exe 机器校验:')
[void]$sb.AppendLine('//   1. 摆法合法: 将帅在九宫; 士只落九宫 5 个斜线点; 象只落 7 个合法象位')
[void]$sb.AppendLine('//      (黑方: (0,2)(0,6)(2,0)(2,4)(2,8)(4,2)(4,6), 红方为行镜像); 兵卒行界;')
[void]$sb.AppendLine('//      将帅不照面; 开局任何一方都不得已被将军。')
[void]$sb.AppendLine('//   2. 红先确有"连照杀": 红方每步都将军, 黑方任何应着都被杀; 注释给出机器求出的最短层数。')
[void]$sb.AppendLine('//   3. 最短杀 >= 5 层, 保证有练习过程而不是一步杀。')
[void]$sb.AppendLine('//   4. 后 4 局另加"惊险"条件(danger=true): 黑方车/卒已构成"进去就闷杀"的威胁,')
[void]$sb.AppendLine('//      红方只要走一步不将军的静着, 黑方 3 层内就把红帅将死; 第一着只有一种成杀走法。')
[void]$sb.AppendLine('//')
[void]$sb.AppendLine('// 历史问题:')
[void]$sb.AppendLine('//   - 旧版黑士摆在 (1,3)/(1,5), 士永远走不到, 属非法局面;')
[void]$sb.AppendLine('//   - 旧版黑象摆在 (2,6)/(4,4)/(2,2): 看着像"偶行偶列又在己方半场", 但象走"田"字,')
[void]$sb.AppendLine('//     全盘只有 7 个象位, 这三点 (r+c) mod 4 与起点不同, 永远走不到 —— 玩家一眼就看出"象到了不可能的地方"。')
[void]$sb.AppendLine('//   校验规则已收紧为"只认 7 个象位", 本文件按此重建。')
[void]$sb.AppendLine('//')
[void]$sb.AppendLine('// 下列数组由 ASCII 棋盘程序生成(与 dumpBoard 互逆), 不再手抄。')
[void]$sb.AppendLine('#ifndef ENDGAMES_HPP')
[void]$sb.AppendLine('#define ENDGAMES_HPP')
[void]$sb.AppendLine('')
[void]$sb.AppendLine('struct Endgame { const wchar_t* name; const int bd[90]; bool danger = false; };')
[void]$sb.AppendLine('')
[void]$sb.AppendLine('static const Endgame ENDGAMES[] = {')

for ($i = 0; $i -lt $data.Count; $i++) {
    $g = $data[$i]
    $rounds = [int](($g.deep + 1) / 2)
    if ($g.danger) {
        [void]$sb.AppendLine("    // $($i+1). $($g.n) —— 惊险局: 红先连照必胜, 最短杀 $($g.deep) 层($rounds 回合); 不将军即遭黑方反杀。")
    } else {
        [void]$sb.AppendLine("    // $($i+1). $($g.n) —— 红先连照必胜, 最短杀 $($g.deep) 层($rounds 回合)。")
    }
    $tail = if ($g.danger) { ', true' } else { '' }
    [void]$sb.AppendLine('    { L"' + $g.n + '", {')
    for ($r = 0; $r -lt 10; $r++) {
        $cells = @()
        for ($c = 0; $c -lt 9; $c++) { $cells += [string](Map-Piece ([string]$g.rows[$r][$c])) }
        [void]$sb.AppendLine("        /*r$r*/ $($cells -join ','),")
    }
    [void]$sb.AppendLine('    }' + $tail + '},')
    [void]$sb.AppendLine('')
}
[void]$sb.AppendLine('};')
[void]$sb.AppendLine('static const int NUM_ENDGAMES = sizeof(ENDGAMES)/sizeof(ENDGAMES[0]);')
[void]$sb.AppendLine('')
[void]$sb.AppendLine('#endif')

$path = Join-Path $d 'endgames.hpp'
[System.IO.File]::WriteAllText($path, $sb.ToString(), (New-Object System.Text.UTF8Encoding($false)))
"已写出 endgames.hpp: $((Get-Item $path).Length) 字节, 共 $($data.Count) 局"
