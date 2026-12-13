package com.xiangqi.app.engine

import kotlin.random.Random
import kotlin.system.measureNanoTime

/** 棋子基础价值（单位：厘分，车约 900）。 */
fun pieceValue(t: Int, crossed: Boolean): Int = when (t) {
    Pieces.PAWN -> if (crossed) 200 else 100
    Pieces.CANNON -> 450
    Pieces.ROOK -> 900
    Pieces.HORSE -> 400
    Pieces.ELEPHANT -> 200
    Pieces.ADVISOR -> 200
    Pieces.KING -> 100000
    else -> 0
}

private val PST_ROOK = arrayOf(
    intArrayOf(-6, 0, 0, 2, 4, 2, 0, 0, -6), intArrayOf(-8, 2, 4, 8, 10, 8, 4, 2, -8),
    intArrayOf(-2, 4, 8, 10, 12, 10, 8, 4, -2), intArrayOf(-2, 8, 10, 14, 16, 14, 10, 8, -2),
    intArrayOf(0, 8, 10, 14, 16, 14, 10, 8, 0), intArrayOf(0, 6, 8, 12, 14, 12, 8, 6, 0),
    intArrayOf(0, 6, 8, 10, 12, 10, 8, 6, 0), intArrayOf(-2, 4, 6, 8, 10, 8, 6, 4, -2),
    intArrayOf(-4, 4, 4, 6, 8, 6, 4, 4, -4), intArrayOf(-6, 0, 2, 4, 6, 4, 2, 0, -6)
)
private val PST_HORSE = arrayOf(
    intArrayOf(-8, -4, -2, -2, -2, -2, -2, -4, -8), intArrayOf(-4, 0, 4, 2, 2, 2, 4, 0, -4),
    intArrayOf(-4, 0, 4, 6, 6, 6, 4, 0, -4), intArrayOf(-2, 2, 6, 8, 10, 8, 6, 2, -2),
    intArrayOf(-2, 4, 8, 10, 12, 10, 8, 4, -2), intArrayOf(-2, 4, 8, 10, 12, 10, 8, 4, -2),
    intArrayOf(-2, 2, 6, 8, 10, 8, 6, 2, -2), intArrayOf(-2, 0, 4, 6, 8, 6, 4, 0, -2),
    intArrayOf(-4, 0, 2, 4, 6, 4, 2, 0, -4), intArrayOf(-8, -4, -2, -4, -4, -4, -2, -4, -8)
)
private val PST_CANNON = arrayOf(
    intArrayOf(0, 0, 4, 0, 0, 0, 4, 0, 0), intArrayOf(0, 4, 6, 8, 6, 8, 6, 4, 0),
    intArrayOf(0, 4, 8, 10, 8, 10, 8, 4, 0), intArrayOf(0, 4, 8, 8, 8, 8, 8, 4, 0),
    intArrayOf(0, 4, 8, 8, 8, 8, 8, 4, 0), intArrayOf(0, 2, 6, 8, 8, 8, 6, 2, 0),
    intArrayOf(0, 2, 4, 6, 6, 6, 4, 2, 0), intArrayOf(0, 2, 4, 6, 6, 6, 4, 2, 0),
    intArrayOf(0, 0, 2, 4, 4, 4, 2, 0, 0), intArrayOf(0, 0, 2, 0, 0, 0, 2, 0, 0)
)
private val PST_PAWN = arrayOf(
    intArrayOf(0, 0, 0, 60, 90, 60, 0, 0, 0), intArrayOf(0, 0, 0, 60, 80, 60, 0, 0, 0),
    intArrayOf(0, 0, 20, 40, 70, 40, 20, 0, 0), intArrayOf(0, 10, 20, 40, 60, 40, 20, 10, 0),
    intArrayOf(10, 10, 20, 50, 60, 50, 20, 10, 10), intArrayOf(10, 20, 30, 50, 60, 50, 30, 20, 10),
    intArrayOf(20, 30, 40, 50, 60, 50, 40, 30, 20), intArrayOf(30, 40, 50, 60, 70, 60, 50, 40, 30),
    intArrayOf(0, 0, 0, 0, 0, 0, 0, 0, 0), intArrayOf(0, 0, 0, 0, 0, 0, 0, 0, 0)
)
private val PST_ADVISOR = arrayOf(
    IntArray(9), IntArray(9), intArrayOf(0, 0, 0, 0, 20, 0, 0, 0, 0),
    IntArray(9), IntArray(9), IntArray(9), IntArray(9),
    intArrayOf(0, 0, 0, 30, 0, 30, 0, 0, 0), intArrayOf(0, 0, 0, 0, 30, 0, 0, 0, 0),
    intArrayOf(0, 0, 0, 0, 30, 0, 0, 0, 0)
)
private val PST_ELEPHANT = arrayOf(
    IntArray(9), IntArray(9), IntArray(9), IntArray(9), IntArray(9), IntArray(9), IntArray(9),
    intArrayOf(0, 0, 20, 0, 0, 0, 20, 0, 0), IntArray(9), intArrayOf(0, 20, 0, 0, 0, 0, 0, 20, 0)
)
private val PST_KING = arrayOf(
    IntArray(9), IntArray(9), intArrayOf(0, 0, 0, 0, 10, 0, 0, 0, 0),
    IntArray(9), IntArray(9), IntArray(9), IntArray(9),
    intArrayOf(0, 0, 0, 10, 10, 10, 0, 0, 0), intArrayOf(0, 0, 0, 20, 20, 20, 0, 0, 0),
    intArrayOf(0, 0, 0, 10, 20, 10, 0, 0, 0)
)

private fun pstVal(t: Int, r: Int, c: Int, side: Int): Int {
    val rr = if (side == 1) r else 9 - r
    return when (t) {
        Pieces.ROOK -> PST_ROOK[rr][c]
        Pieces.HORSE -> PST_HORSE[rr][c]
        Pieces.CANNON -> PST_CANNON[rr][c]
        Pieces.PAWN -> PST_PAWN[rr][c]
        Pieces.ADVISOR -> PST_ADVISOR[rr][c]
        Pieces.ELEPHANT -> PST_ELEPHANT[rr][c]
        Pieces.KING -> PST_KING[rr][c]
        else -> 0
    }
}

/** 从 side 视角的静态评估（正值对 side 有利）。 */
fun evaluate(b: Board, side: Int): Int {
    var red = 0; var blk = 0
    for (r in 0 until 10) for (c in 0 until 9) {
        val p = b.b[r][c]
        if (p == 0) continue
        val t = absv(p); val s = sideOf(p)
        val crossed = t == Pieces.PAWN && ((s == 1 && r <= 4) || (s == -1 && r >= 5))
        val v = pieceValue(t, crossed) + pstVal(t, r, c, s)
        if (s == 1) red += v else blk += v
    }
    return if (side == 1) red - blk else blk - red
}

/**
 * AI 引擎：Alpha-Beta 剪枝 + 迭代加深 + 静态搜索，MVV-LVA 着法排序，限时中断。
 * 低难度在前若干接近走法中随机，制造平滑的难度梯度。
 */
class Engine(seed: Long? = null) {
    @Volatile var stop = false
    var nodes = 0
    var best: Move = Move.INVALID
    var searchedDepth = 0
    var level = 4 // 1..6
    private val rng: Random = if (seed != null) Random(seed) else Random(System.currentTimeMillis())

    var timeScale = 1.0 // 仅测试/回归使用

    private var deadlineNanos = 0L
    private var tcNode = 0

    private fun checkStop(): Boolean {
        if (stop) return true
        if (++tcNode >= 1024) {
            tcNode = 0
            if (System.nanoTime() > deadlineNanos) { stop = true; return true }
        }
        return false
    }

    private fun maxDepth(lv: Int): Int = intArrayOf(2, 3, 4, 4, 5, 6)[lv - 1]

    private fun timeLimit(lv: Int): Double =
        doubleArrayOf(0.6, 1.0, 1.2, 2.6, 5.0, 8.0)[lv - 1] * timeScale

    private fun order(b: Board, mv: MutableList<Move>) {
        // insertion sort by captured value desc, mover value asc（MVV-LVA）
        mv.sortWith(compareByDescending<Move> { m ->
            (if (m.captured != 0) pieceValue(absv(m.captured), false) else 0) -
                (if (m.captured != 0) pieceValue(absv(b.b[m.fr][m.fc]), false) else 0)
        })
    }

    private fun quiesce(b: Board, side: Int, alphaIn: Int, beta: Int): Int {
        if (checkStop()) return 0
        nodes++
        var alpha = alphaIn
        var stand = evaluate(b, side)
        if (stand >= beta) return beta
        if (stand > alpha) alpha = stand
        val caps = b.genLegal(side).filter { it.captured != 0 }.toMutableList()
        if (caps.isEmpty()) return alpha
        order(b, caps)
        for (m in caps) {
            b.makeMove(m)
            val v = -quiesce(b, -side, -beta, -alpha)
            b.unmakeMove(m)
            if (stop) return 0
            if (v >= beta) return beta
            if (v > alpha) alpha = v
        }
        return alpha
    }

    private fun search(b: Board, side: Int, depth: Int, alphaIn: Int, beta: Int): Int {
        if (checkStop()) return 0
        nodes++
        var alpha = alphaIn
        if (depth == 0) return quiesce(b, side, alpha, beta)
        val mv = b.genLegal(side)
        if (mv.isEmpty()) return -1000000 + (nodes and 1023) // 被将死或困毙
        order(b, mv)
        var best = -1000000000
        for (m in mv) {
            b.makeMove(m)
            val v = -search(b, -side, depth - 1, -beta, -alpha)
            b.unmakeMove(m)
            if (stop) return 0
            if (v > best) best = v
            if (best > alpha) alpha = best
            if (alpha >= beta) break
        }
        return best
    }

    /** 迭代加深，返回最佳走法（写入 [best]）。 */
    fun think(start: Board, side: Int) {
        stop = false; nodes = 0; searchedDepth = 0
        val b = Board()
        for (r in 0 until 10) System.arraycopy(start.b[r], 0, b.b[r], 0, 9)
        b.syncKings()

        var root = b.genLegal(side)
        if (root.isEmpty()) { best = Move.INVALID; return }
        order(b, root)

        val maxd = maxDepth(level)
        val tlim = timeLimit(level)
        deadlineNanos = System.nanoTime() + (tlim * 1_000_000_000).toLong()
        val t0 = System.nanoTime()
        var bestMove = root[0]
        var lastBestScore = -1000000000

        for (d in 1..maxd) {
            if (stop) break
            var alpha = -1000000000
            var cur = root[0]
            var completed = true
            for (m in root) {
                b.makeMove(m)
                val v = -search(b, -side, d - 1, -1000000000, -alpha)
                b.unmakeMove(m)
                if (stop) { completed = false; break }
                if (v > alpha) { alpha = v; cur = m }
                if (alpha > 900000) break // 必杀
            }
            if (!completed) break
            bestMove = cur
            best = bestMove
            lastBestScore = alpha
            searchedDepth = d
            if ((System.nanoTime() - t0) / 1_000_000_000.0 > tlim) break
        }
        best = bestMove

        // 低难度“接近最佳”随机：用静态搜索给每个根着法重打分，在差距 ≤ margin 内随机。
        if (level < 6 && root.size > 1 && !stop && lastBestScore <= 900000) {
            val margin = intArrayOf(220, 60, 70, 30, 12)[level - 1]
            val permille = intArrayOf(820, 300, 300, 110, 40)[level - 1]
            if (rng.nextInt(1000) < permille) {
                val sh = ArrayList<Pair<Int, Move>>()
                for (m in root) {
                    b.makeMove(m)
                    val s = -quiesce(b, -side, -1000000000, 1000000000)
                    b.unmakeMove(m)
                    if (stop) break
                    sh.add(s to m)
                }
                if (sh.isNotEmpty() && !stop) {
                    val bs = sh.maxOf { it.first }
                    val cand = sh.filter { it.first >= bs - margin }.map { it.second }.toMutableList()
                    cand.add(bestMove)
                    best = cand[rng.nextInt(cand.size)]
                }
            }
        }
    }
}
