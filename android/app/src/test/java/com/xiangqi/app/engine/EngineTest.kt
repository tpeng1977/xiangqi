package com.xiangqi.app.engine

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

/**
 * 规则/AI 自检，与 Windows 版 test.cpp 的断言一一对应。
 */
class EngineTest {

    private fun emptyBoard(g: Board) {
        for (r in 0 until 10) g.b[r].fill(0)
        g.b[9][4] = Pieces.KING
        g.b[0][4] = -Pieces.KING
        g.b[1][4] = -Pieces.ADVISOR
        g.syncKings()
    }

    private fun hasMove(mv: List<Move>, fr: Int, fc: Int, tr: Int, tc: Int) =
        mv.any { it.fr == fr && it.fc == fc && it.tr == tr && it.tc == tc }

    @Test
    fun initialMovesReasonable() {
        val b = Board()
        val nm = b.genLegal(1).size
        assertTrue("初始走法数=$nm", nm in 30..50)
        assertFalse(b.inCheck(1))
        assertFalse(b.inCheck(-1))
    }

    @Test
    fun generalsFaceToFaceIsCheck() {
        val c = Board(); emptyBoard(c)
        c.b[1][4] = 0 // 移开阻挡 → 照面
        assertTrue(c.inCheck(1))
        assertTrue(c.inCheck(-1))
    }

    @Test
    fun horseLegBlocked() {
        val g = Board(); emptyBoard(g)
        g.b[9][1] = Pieces.HORSE
        g.b[8][1] = Pieces.PAWN // 蹩马腿
        assertFalse(hasMove(g.genLegal(1), 9, 1, 7, 2))
        g.b[8][1] = 0
        assertTrue(hasMove(g.genLegal(1), 9, 1, 7, 2))
    }

    @Test
    fun cannonNeedsScreen() {
        val g = Board(); emptyBoard(g)
        g.b[7][1] = Pieces.CANNON; g.b[5][1] = Pieces.PAWN; g.b[3][1] = -Pieces.PAWN
        val mv = g.genLegal(1)
        assertTrue(mv.any { it.fr == 7 && it.fc == 1 && it.tr == 3 && it.tc == 1 && it.captured != 0 })
        assertFalse(mv.any { it.fr == 7 && it.fc == 1 && it.tr == 8 && it.tc == 1 && it.captured != 0 })
    }

    @Test
    fun pawnCrossingRules() {
        val g = Board(); emptyBoard(g)
        g.b[4][4] = Pieces.PAWN // 过河
        val crossed = g.genLegal(1)
        assertTrue(hasMove(crossed, 4, 4, 4, 3))
        assertTrue(hasMove(crossed, 4, 4, 4, 5))
        g.b[4][4] = 0; g.b[6][4] = Pieces.PAWN // 未过河
        val home = g.genLegal(1)
        assertFalse(hasMove(home, 6, 4, 6, 3))
        assertFalse(hasMove(home, 6, 4, 7, 4)) // 兵不能后退
    }

    @Test
    fun pawnSideAttackAfterCrossing() {
        val g = Board(); emptyBoard(g)
        g.b[9][4] = 0; g.b[9][3] = Pieces.KING
        g.b[8][4] = -Pieces.PAWN
        g.syncKings()
        assertTrue(g.attacked(8, 3, -1))
        assertTrue(g.attacked(8, 5, -1))
        assertFalse(hasMove(g.genLegal(1), 9, 3, 8, 3))

        val h = Board(); emptyBoard(h)
        h.b[0][4] = 0; h.b[0][3] = -Pieces.KING; h.b[1][4] = 0
        h.b[0][4] = Pieces.PAWN
        h.syncKings()
        assertTrue(h.inCheck(-1))

        val k = Board(); emptyBoard(k)
        k.b[6][4] = Pieces.PAWN
        assertFalse(k.attacked(6, 3, 1))
    }

    @Test
    fun rookBlockedByAdvisor() {
        val g = Board(); emptyBoard(g)
        g.b[2][4] = Pieces.ROOK // 被 (1,4) 士挡住
        assertFalse(g.inCheck(-1))
        g.b[1][4] = 0
        assertTrue(g.inCheck(-1))
    }

    @Test
    fun aiSelfPlayTerminates() {
        val g = Board()
        val e1 = Engine(seed = 1); val e2 = Engine(seed = 2)
        e1.level = 1; e2.level = 1
        var side = 1
        var ply = 0
        var noCap = 0
        while (ply < 600) {
            val snap = Board(); for (r in 0 until 10) System.arraycopy(g.b[r], 0, snap.b[r], 0, 9)
            val e = if (side == 1) e1 else e2
            e.think(snap, side)
            val m = e.best
            assertFalse("AI 未返回走法", m.isInvalid)
            if (g.b[m.tr][m.tc] != 0) noCap = 0 else noCap++
            g.makeMove(m)
            assertFalse("非法走法导致被将军", g.inCheck(side))
            side = -side
            ply++
            if (!g.hasLegal(side)) break
            if (noCap >= 120) break
        }
        assertTrue(ply < 600)
    }

    @Test
    fun hashRestoresAfterUnmake() {
        val g = Board()
        val h1 = g.computeHash()
        val captured = g.b[5][4]
        val m = Move(6, 4, 5, 4, captured)
        g.makeMove(m)
        val h2 = g.computeHash()
        g.unmakeMove(m)
        assertEquals(h1, g.computeHash())
        assertFalse(h1 == h2)
    }

    @Test
    fun findKingFallbackAndSync() {
        val g = Board()
        g.b[9][4] = 0; g.b[9][5] = Pieces.KING
        g.b[0][4] = 0; g.b[0][3] = -Pieces.KING
        val r = g.findKing(1); assertEquals(9, r[0]); assertEquals(5, r[1])
        val k = g.findKing(-1); assertEquals(0, k[0]); assertEquals(3, k[1])
        g.syncKings()
    }

    @Test
    fun legalMovesResolveCheck() {
        val g = Board()
        for (r in 0 until 10) g.b[r].fill(0)
        g.b[9][5] = Pieces.KING; g.b[0][3] = -Pieces.KING
        g.b[1][3] = -Pieces.ADVISOR
        g.b[3][3] = Pieces.ROOK
        g.syncKings()
        assertFalse(g.inCheck(-1))
        g.b[1][3] = 0
        assertTrue(g.inCheck(-1))
        for (m in g.genLegal(-1)) {
            val t = Board(); for (r in 0 until 10) System.arraycopy(g.b[r], 0, t.b[r], 0, 9)
            t.makeMove(m)
            assertFalse("合法着法未解将", t.inCheck(-1))
        }
    }

    @Test
    fun allEndgamesLegal() {
        val blkEle = setOf(0 to 2, 0 to 6, 2 to 0, 2 to 4, 2 to 8, 4 to 2, 4 to 6)
        val redEle = setOf(9 to 2, 9 to 6, 7 to 0, 7 to 4, 7 to 8, 5 to 2, 5 to 6)

        for (eg in Endgames.all) {
            val g = Board()
            g.loadBoard(eg.board)
            val bk = g.findKing(-1); val rk = g.findKing(1)
            assertTrue("${eg.name} 黑将不在九宫", bk[0] in 0..2 && bk[1] in 3..5)
            assertTrue("${eg.name} 红帅不在九宫", rk[0] in 7..9 && rk[1] in 3..5)

            for (r in 0 until 10) for (c in 0 until 9) {
                val p = g.b[r][c]; val t = absv(p)
                if (t == Pieces.ADVISOR) {
                    val ok = if (p > 0)
                        ((r == 7 || r == 9) && (c == 3 || c == 5)) || (r == 8 && c == 4)
                    else
                        ((r == 0 || r == 2) && (c == 3 || c == 5)) || (r == 1 && c == 4)
                    assertTrue("${eg.name} 士在非法点($r,$c)", ok)
                }
                if (t == Pieces.ELEPHANT) {
                    val ok = (if (p > 0) redEle else blkEle).contains(r to c)
                    assertTrue("${eg.name} 象在不可能点($r,$c)", ok)
                }
            }
            assertFalse("${eg.name} 开局黑方被将军", g.inCheck(-1))
            assertFalse("${eg.name} 开局红方被将军", g.inCheck(1))
            val openers = g.genLegal(1)
            assertFalse("${eg.name} 开局存在吃将着法", openers.any { it.captured == -Pieces.KING })
        }
    }

    @Test
    fun dangerEndgamesCount() {
        assertTrue(Endgames.all.count { it.danger } >= 4)
    }

    @Test
    fun controllerUndoRestoresBoard() {
        val c = GameController()
        c.newGame()
        val opener = c.board.genLegal(1).first()
        val before = c.board.b[opener.fr][opener.fc]
        c.applyMove(opener)
        assertEquals(1, c.history.size)
        c.undo()
        assertTrue(c.history.isEmpty())
        assertEquals(before, c.board.b[opener.fr][opener.fc])
        assertEquals(0, c.board.b[opener.tr][opener.tc])
        assertTrue(c.moveLog.isEmpty())
    }

    @Test
    fun controllerUndoTwoPliesHumanVsAi() {
        val c = GameController()
        c.mode = 0
        c.newGame()
        val m1 = c.board.genLegal(1).first()
        c.applyMove(m1)
        val m2 = c.board.genLegal(-1).first()
        c.applyMove(m2)
        assertEquals(2, c.history.size)
        c.undo()
        assertTrue("人机悔棋应退回到红方回合", c.history.isEmpty())
        assertTrue(c.moveLog.isEmpty())
    }
}
