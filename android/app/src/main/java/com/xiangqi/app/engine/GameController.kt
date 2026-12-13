package com.xiangqi.app.engine

import kotlin.math.abs

/** 走子后需要反馈给界面的事件（用于音效/状态栏）。 */
enum class GameEvent { NONE, MOVE, CAPTURE, CHECK, WIN_RED, WIN_BLACK, DRAW }

/**
 * 对局状态机，与 Windows 版 GameApp 行为对等：模式切换、悔棋、提示、残局载入、
 * 将军/将死/困毙/三次重复/无吃子 60 回合和棋判定、中式记谱。
 */
class GameController {
    val board = Board()
    val engine = Engine()

    var mode = 0            // 0=执红(AI黑) 1=执黑(AI红) 2=双人
    var sideToMove = 1      // 1 红 / -1 黑
    var difficulty = 2      // 1..6
    var winner = 0          // 0 无 1 红胜 -1 黑胜 2 和棋
    var gameOver = false
    var checkSide = 0
    var currentEg = -1

    val history = ArrayList<Move>()
    val moveLog = ArrayList<String>()
    private val hashHist = ArrayList<Long>()
    private var noCapPly = 0

    var selR = -1; var selC = -1
    val selTargets = ArrayList<Move>()
    var lastMove: Move = Move.INVALID
    var hintMove: Move = Move.INVALID

    companion object {
        private val RED_CH = "帅仕相马车炮兵"
        private val BLK_CH = "将士象马车炮卒"
        private val CNUM = "一二三四五六七八九"
        val LEVEL_NAMES = listOf("入门", "初级", "进阶", "高级", "大师", "国手")
    }

    init {
        engine.level = difficulty
        hashHist.add(board.computeHash())
    }

    fun isAITurn(): Boolean = when (mode) {
        0 -> sideToMove == -1
        1 -> sideToMove == 1
        else -> false
    }

    fun humanTurn(): Boolean = when (mode) {
        2 -> true
        0 -> sideToMove == 1
        else -> sideToMove == -1
    }

    fun clearSelection() {
        selR = -1; selC = -1; selTargets.clear()
    }

    fun newGame() {
        board.reset()
        sideToMove = 1; gameOver = false; winner = 0; checkSide = 0
        history.clear(); moveLog.clear(); hashHist.clear(); noCapPly = 0
        clearSelection(); lastMove = Move.INVALID; hintMove = Move.INVALID
        currentEg = -1
        hashHist.add(board.computeHash())
    }

    fun loadEndgame(i: Int) {
        val eg = Endgames.all[i]
        board.loadBoard(eg.board)
        sideToMove = 1; gameOver = false; winner = 0; checkSide = 0
        history.clear(); moveLog.clear(); hashHist.clear(); noCapPly = 0
        clearSelection(); lastMove = Move.INVALID; hintMove = Move.INVALID
        currentEg = i
        hashHist.add(board.computeHash())
    }

    fun legalTargets(r: Int, c: Int): List<Move> =
        board.genLegal(sideToMove).filter { it.fr == r && it.fc == c }

    /** 校验并落子；返回界面事件。 */
    fun applyMove(m: Move): GameEvent {
        if (gameOver) return GameEvent.NONE
        val legal = board.genLegal(sideToMove)
        val found = legal.firstOrNull {
            it.fr == m.fr && it.fc == m.fc && it.tr == m.tr && it.tc == m.tc
        } ?: return GameEvent.NONE

        clearSelection()
        hintMove = Move.INVALID
        lastMove = found

        val notation = notate(found, sideToMove)
        moveLog.add("${history.size + 1}. ${if (sideToMove == 1) "红" else "黑"} $notation")

        board.makeMove(found)
        history.add(found)
        hashHist.add(board.computeHash())
        var event: GameEvent
        if (found.captured != 0) { noCapPly = 0; event = GameEvent.CAPTURE } else { noCapPly++; event = GameEvent.MOVE }

        val mover = sideToMove
        sideToMove = -sideToMove

        // 兜底：将/帅被吃或丢失立即终局
        val redK = board.findKing(1); val blkK = board.findKing(-1)
        if (absv(found.captured) == Pieces.KING || redK[0] < 0 || blkK[0] < 0) {
            gameOver = true; winner = mover
            return if (winner == 1) GameEvent.WIN_RED else GameEvent.WIN_BLACK
        }

        checkSide = if (board.inCheck(sideToMove)) sideToMove else 0
        if (!board.hasLegal(sideToMove)) {
            gameOver = true; winner = mover
            return if (winner == 1) GameEvent.WIN_RED else GameEvent.WIN_BLACK
        }
        if (checkSide != 0) event = GameEvent.CHECK

        var cnt = 0
        for (h in hashHist) if (h == hashHist.last()) cnt++
        if (cnt >= 3) { gameOver = true; winner = 2; return GameEvent.DRAW }
        if (noCapPly >= 120) { gameOver = true; winner = 2; return GameEvent.DRAW }
        return event
    }

    /** 悔棋：双人退 1 步，人机退 2 步（回到自己回合）。 */
    fun undo() {
        if (history.isEmpty()) return
        val n = if (mode == 2) 1 else 2
        repeat(n) {
            if (history.isEmpty()) return@repeat
            val m = history.removeAt(history.size - 1)
            if (moveLog.isNotEmpty()) moveLog.removeAt(moveLog.size - 1)
            board.unmakeMove(m)
            if (hashHist.isNotEmpty()) hashHist.removeAt(hashHist.size - 1)
            noCapPly = 0
            sideToMove = -sideToMove
        }
        gameOver = false; winner = 0
        checkSide = if (board.inCheck(sideToMove)) sideToMove else 0
        clearSelection()
        lastMove = if (history.isEmpty()) Move.INVALID else history.last()
        hintMove = Move.INVALID
    }

    fun statusText(): String = when {
        gameOver -> when (winner) {
            1 -> "红方胜！"
            -1 -> "黑方胜！"
            else -> "和棋"
        }
        checkSide != 0 -> "将军！"
        else -> if (sideToMove == 1) "红方走棋" else "黑方走棋"
    }

    /** 中式记谱 + 起止坐标 + 吃子标记，与 Windows 版一致。 */
    fun notate(m: Move, side: Int): String {
        val ap = absv(board.b[m.fr][m.fc])
        val piece = (if (side > 0) RED_CH else BLK_CH)[ap - 1]
        val of = if (side > 0) 8 - m.fc else m.fc
        val tf = if (side > 0) 8 - m.tc else m.tc
        val s = StringBuilder().append(piece).append(CNUM[of])
        if (m.tc != m.fc) {
            if (ap == Pieces.HORSE || ap == Pieces.ELEPHANT || ap == Pieces.ADVISOR || ap == Pieces.KING) {
                val fwd = if (side == 1) m.tr < m.fr else m.tr > m.fr
                s.append(if (fwd) "进" else "退").append(CNUM[tf])
            } else {
                s.append("平").append(CNUM[tf])
            }
        } else {
            val fwd = if (side == 1) m.tr < m.fr else m.tr > m.fr
            when (ap) {
                Pieces.KING -> s.append(if (fwd) "进" else "退").append(CNUM[0])
                Pieces.HORSE, Pieces.ELEPHANT, Pieces.ADVISOR ->
                    s.append(if (fwd) "进" else "退").append(CNUM[tf])
                else -> s.append(if (fwd) "进" else "退").append(CNUM[abs(m.tr - m.fr) - 1])
            }
        }
        s.append(" (${m.fr},${m.fc})→(${m.tr},${m.tc})")
        if (m.captured != 0) {
            val pc = (if (sideOf(m.captured) > 0) RED_CH else BLK_CH)[absv(m.captured) - 1]
            s.append(" x").append(pc)
        }
        return s.toString()
    }

    fun endgameStatus(i: Int): String {
        val eg = Endgames.all[i]
        return if (eg.danger) "${eg.name}（红先·一错即败）" else "残局：${eg.name}（红先）"
    }
}
