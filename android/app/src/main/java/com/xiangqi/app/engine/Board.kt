package com.xiangqi.app.engine

import kotlin.random.Random

/**
 * 棋盘规则引擎（自 C++17 版 xiangqi.hpp 对等移植，规则行为保持一致）。
 *
 * 棋子取值：红方为正（帅=1 仕=2 相=3 马=4 车=5 炮=6 兵=7），黑方为负；0 为空。
 * 行 0..9（0 为黑方底线，9 为红方底线），列 0..8。
 */
object Pieces {
    const val EMPTY = 0
    const val KING = 1
    const val ADVISOR = 2
    const val ELEPHANT = 3
    const val HORSE = 4
    const val ROOK = 5
    const val CANNON = 6
    const val PAWN = 7
}

fun absv(p: Int): Int = if (p < 0) -p else p
fun sideOf(p: Int): Int = if (p > 0) 1 else if (p < 0) -1 else 0

class Board {
    val b = Array(10) { IntArray(9) }

    // 将帅位置缓存：下标 side+1（1=红，2=黑）。仅 makeMove/unmakeMove 维护；
    // 任何直接改写 b[][] 的载入路径都必须调用 [syncKings] 重建缓存。
    private val kr = IntArray(3)
    private val kc = IntArray(3)
    var zob: Long = 0L

    companion object {
        private val zt = Array(15) { LongArray(90) }
        private var zinit = false

        private fun initZob() {
            if (zinit) return
            val rng = Random(1234567890123456789L)
            for (p in 1 until 15) for (s in 0 until 90) zt[p][s] = rng.nextLong()
            zinit = true
        }
    }

    init {
        initZob()
        reset()
    }

    fun reset() {
        val back = intArrayOf(
            Pieces.ROOK, Pieces.HORSE, Pieces.ELEPHANT, Pieces.ADVISOR, Pieces.KING,
            Pieces.ADVISOR, Pieces.ELEPHANT, Pieces.HORSE, Pieces.ROOK
        )
        for (r in 0 until 10) b[r].fill(0)
        for (c in 0 until 9) {
            b[0][c] = -back[c]
            b[9][c] = back[c]
        }
        b[2][1] = -Pieces.CANNON; b[2][7] = -Pieces.CANNON
        b[7][1] = Pieces.CANNON; b[7][7] = Pieces.CANNON
        b[3][0] = -Pieces.PAWN; b[3][2] = -Pieces.PAWN; b[3][4] = -Pieces.PAWN
        b[3][6] = -Pieces.PAWN; b[3][8] = -Pieces.PAWN
        b[6][0] = Pieces.PAWN; b[6][2] = Pieces.PAWN; b[6][4] = Pieces.PAWN
        b[6][6] = Pieces.PAWN; b[6][8] = Pieces.PAWN
        kr[1] = 9; kc[1] = 4; kr[2] = 0; kc[2] = 4
        zob = 0L
    }

    fun inBounds(r: Int, c: Int): Boolean = r in 0..9 && c in 0..8

    /** 重建将帅位置缓存（扫描全盘），用于自定义局面载入后同步。 */
    fun syncKings() {
        kr[1] = -1; kc[1] = -1; kr[2] = -1; kc[2] = -1
        for (r in 0 until 10) for (c in 0 until 9) {
            val p = b[r][c]
            if (absv(p) != Pieces.KING) continue
            val idx = if (sideOf(p) == 1) 1 else 2
            kr[idx] = r; kc[idx] = c
        }
    }

    /** 取将/帅位置；缓存不可信时回退扫描全盘，避免缓存错位导致“将帅被吃还不判负”。 */
    fun findKing(side: Int): IntArray {
        val idx = if (side == 1) 1 else 2
        val rr = kr[idx]; val cc = kc[idx]
        if (rr in 0..9 && cc in 0..8 && b[rr][cc] != 0 &&
            absv(b[rr][cc]) == Pieces.KING && sideOf(b[rr][cc]) == side
        ) return intArrayOf(rr, cc)
        for (r in 0 until 10) for (c in 0 until 9) {
            val p = b[r][c]
            if (p != 0 && absv(p) == Pieces.KING && sideOf(p) == side) return intArrayOf(r, c)
        }
        return intArrayOf(-1, -1)
    }

    /** 判断 (r,c) 是否被 att(1 红 / -1 黑) 攻击。 */
    fun attacked(r: Int, c: Int, att: Int): Boolean {
        if (!inBounds(r, c)) return true
        // 兵/卒：正前方 + 过河后的左右（横向控制同排相邻格）
        if (att == 1) {
            if (r + 1 <= 9 && b[r + 1][c] == Pieces.PAWN) return true
            if (r <= 4) {
                if (c >= 1 && b[r][c - 1] == Pieces.PAWN) return true
                if (c + 1 < 9 && b[r][c + 1] == Pieces.PAWN) return true
            }
        } else {
            if (r - 1 >= 0 && b[r - 1][c] == -Pieces.PAWN) return true
            if (r >= 5) {
                if (c >= 1 && b[r][c - 1] == -Pieces.PAWN) return true
                if (c + 1 < 9 && b[r][c + 1] == -Pieces.PAWN) return true
            }
        }
        // 马
        val mdr = intArrayOf(-1, -1, 1, 1, -2, -2, 2, 2)
        val mdc = intArrayOf(-2, 2, -2, 2, -1, 1, -1, 1)
        for (i in 0 until 8) {
            val mr = r - mdr[i]; val mc = c - mdc[i]
            if (!inBounds(mr, mc) || b[mr][mc] != att * Pieces.HORSE) continue
            val lr: Int; val mc2: Int
            if (absv(mdr[i]) == 1) { lr = mr; mc2 = mc + if (mdc[i] > 0) 1 else -1 }
            else { lr = mr + if (mdr[i] > 0) 1 else -1; mc2 = mc }
            if (b[lr][mc2] == 0) return true
        }
        // 车 / 将帅照面 / 炮
        val dr = intArrayOf(-1, 1, 0, 0); val dc = intArrayOf(0, 0, -1, 1)
        for (d in 0 until 4) {
            var cr = r + dr[d]; var cc = c + dc[d]
            while (inBounds(cr, cc)) {
                val p = b[cr][cc]
                if (p != 0) {
                    if (sideOf(p) == att) {
                        if (absv(p) == Pieces.ROOK) return true
                        if (absv(p) == Pieces.KING && dc[d] == 0) return true // 纵向照面
                    }
                    // 第一个子（任意方）作炮架，找第二个子是否为炮
                    var c2 = cr + dr[d]; var c3 = cc + dc[d]
                    while (inBounds(c2, c3)) {
                        val p2 = b[c2][c3]
                        if (p2 != 0) {
                            if (absv(p2) == Pieces.CANNON && sideOf(p2) == att) return true
                            break
                        }
                        c2 += dr[d]; c3 += dc[d]
                    }
                    break
                }
                cr += dr[d]; cc += dc[d]
            }
        }
        return false
    }

    fun inCheck(side: Int): Boolean {
        val k = findKing(side)
        if (k[0] < 0) return true
        return attacked(k[0], k[1], -side)
    }

    fun makeMove(m: Move) {
        val p = b[m.fr][m.fc]
        b[m.tr][m.tc] = p
        b[m.fr][m.fc] = 0
        if (absv(p) == Pieces.KING) {
            val idx = if (sideOf(p) == 1) 1 else 2
            kr[idx] = m.tr; kc[idx] = m.tc
        }
    }

    fun unmakeMove(m: Move) {
        val p = b[m.tr][m.tc]
        b[m.fr][m.fc] = p
        b[m.tr][m.tc] = m.captured
        if (absv(p) == Pieces.KING) {
            val idx = if (sideOf(p) == 1) 1 else 2
            kr[idx] = m.fr; kc[idx] = m.fc
        }
    }

    /** 生成伪走法（未校验将帅安全）。 */
    fun genPseudo(side: Int, out: MutableList<Move>) {
        val rlo = if (side == 1) 7 else 0 // 九宫行范围：红 7..9，黑 0..2
        for (r in 0 until 10) for (c in 0 until 9) {
            val p = b[r][c]
            if (sideOf(p) != side) continue
            val t = absv(p)

            fun tryMove(tr: Int, tc: Int) {
                if (!inBounds(tr, tc)) return
                val q = b[tr][tc]
                if (sideOf(q) == side) return
                if (q != 0 && absv(q) == Pieces.KING) return // 象棋中不存在“吃将”着法
                out.add(Move(r, c, tr, tc, q))
            }

            when (t) {
                Pieces.KING -> {
                    val kdr = intArrayOf(-1, 1, 0, 0); val kdc = intArrayOf(0, 0, -1, 1)
                    for (k in 0 until 4) {
                        val tr = r + kdr[k]; val tc = c + kdc[k]
                        if (tr >= rlo && tr <= rlo + 2 && tc >= 3 && tc <= 5) tryMove(tr, tc)
                    }
                }
                Pieces.ADVISOR -> {
                    val adr = intArrayOf(-1, -1, 1, 1); val adc = intArrayOf(-1, 1, -1, 1)
                    for (k in 0 until 4) {
                        val tr = r + adr[k]; val tc = c + adc[k]
                        if (tr >= rlo && tr <= rlo + 2 && tc >= 3 && tc <= 5) tryMove(tr, tc)
                    }
                }
                Pieces.ELEPHANT -> {
                    val edr = intArrayOf(-2, -2, 2, 2); val edc = intArrayOf(-2, 2, -2, 2)
                    for (k in 0 until 4) {
                        val tr = r + edr[k]; val tc = c + edc[k]
                        if (!inBounds(tr, tc)) continue
                        if (side == 1 && tr < 5) continue
                        if (side == -1 && tr > 4) continue
                        if (b[r + edr[k] / 2][c + edc[k] / 2] != 0) continue // 塞象眼
                        tryMove(tr, tc)
                    }
                }
                Pieces.HORSE -> {
                    val hdr = intArrayOf(-2, -2, -1, -1, 1, 1, 2, 2)
                    val hdc = intArrayOf(-1, 1, -2, 2, -2, 2, -1, 1)
                    for (k in 0 until 8) {
                        val tr = r + hdr[k]; val tc = c + hdc[k]
                        if (!inBounds(tr, tc)) continue
                        val lr: Int; val lc: Int
                        if (absv(hdr[k]) == 2) { lr = r + hdr[k] / 2; lc = c }
                        else { lr = r; lc = c + hdc[k] / 2 }
                        if (b[lr][lc] != 0) continue // 蹩马腿
                        tryMove(tr, tc)
                    }
                }
                Pieces.ROOK -> {
                    val rdr = intArrayOf(-1, 1, 0, 0); val rdc = intArrayOf(0, 0, -1, 1)
                    for (k in 0 until 4) {
                        var tr = r + rdr[k]; var tc = c + rdc[k]
                        while (inBounds(tr, tc)) {
                            val q = b[tr][tc]
                            if (q == 0) {
                                out.add(Move(r, c, tr, tc, 0))
                            } else {
                                if (sideOf(q) != side && absv(q) != Pieces.KING)
                                    out.add(Move(r, c, tr, tc, q))
                                break
                            }
                            tr += rdr[k]; tc += rdc[k]
                        }
                    }
                }
                Pieces.CANNON -> {
                    val cdr = intArrayOf(-1, 1, 0, 0); val cdc = intArrayOf(0, 0, -1, 1)
                    for (k in 0 until 4) {
                        var tr = r + cdr[k]; var tc = c + cdc[k]
                        while (inBounds(tr, tc) && b[tr][tc] == 0) {
                            out.add(Move(r, c, tr, tc, 0))
                            tr += cdr[k]; tc += cdc[k]
                        }
                        tr += cdr[k]; tc += cdc[k]
                        while (inBounds(tr, tc) && b[tr][tc] == 0) { tr += cdr[k]; tc += cdc[k] }
                        if (inBounds(tr, tc)) {
                            val q = b[tr][tc]
                            if (sideOf(q) != side && absv(q) != Pieces.KING)
                                out.add(Move(r, c, tr, tc, q))
                        }
                    }
                }
                Pieces.PAWN -> {
                    val fw = if (side == 1) -1 else 1 // 红向前=row-1
                    val tr = r + fw; val tc = c
                    if (inBounds(tr, tc)) {
                        val q = b[tr][tc]
                        if (sideOf(q) != side && absv(q) != Pieces.KING) out.add(Move(r, c, tr, tc, q))
                    }
                    val crossed = if (side == 1) r <= 4 else r >= 5
                    if (crossed) {
                        for (dc2 in intArrayOf(-1, 1)) {
                            val tc2 = c + dc2
                            if (!inBounds(r, tc2)) continue
                            val q = b[r][tc2]
                            if (sideOf(q) != side && absv(q) != Pieces.KING) out.add(Move(r, c, r, tc2, q))
                        }
                    }
                }
            }
        }
    }

    /** 生成合法走法：就地 make/unmake 过滤出走完后己方将/帅安全的着法。 */
    fun genLegal(side: Int): MutableList<Move> {
        val ps = ArrayList<Move>()
        genPseudo(side, ps)
        val out = ArrayList<Move>()
        for (m in ps) {
            makeMove(m)
            val ok = !inCheck(side)
            unmakeMove(m)
            if (ok) out.add(m)
        }
        return out
    }

    fun hasLegal(side: Int): Boolean = genLegal(side).isNotEmpty()

    fun computeHash(): Long {
        var h = 0L
        for (r in 0 until 10) for (c in 0 until 9) {
            val p = b[r][c]
            if (p == 0) continue
            val idx = if (p > 0) p else (7 - p) // 红 1..7，黑 8..14
            h = h xor zt[idx][r * 9 + c]
        }
        return h
    }

    /** 从二维数组载入局面并同步将帅缓存（残局/自定义局面用）。 */
    fun loadBoard(src: IntArray) {
        for (r in 0 until 10) for (c in 0 until 9) b[r][c] = src[r * 9 + c]
        syncKings()
    }
}
