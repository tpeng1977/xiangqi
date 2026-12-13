package com.xiangqi.app.ui

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.RadialGradient
import android.graphics.RectF
import android.graphics.Shader
import android.util.AttributeSet
import android.view.MotionEvent
import android.view.View
import com.xiangqi.app.engine.Board
import com.xiangqi.app.engine.GameController
import com.xiangqi.app.engine.Pieces
import com.xiangqi.app.engine.absv
import com.xiangqi.app.engine.sideOf
import kotlin.math.abs
import kotlin.math.min

/**
 * 棋盘自绘 View：木纹棋盘、九宫斜线、楚河汉界、立体棋子、选中/合法着法/上一步/提示/将军高亮。
 */
class BoardView @JvmOverloads constructor(
    context: Context, attrs: AttributeSet? = null
) : View(context, attrs) {

    var controller: GameController? = null
    var onTap: ((r: Int, c: Int) -> Unit)? = null

    private val redCh = "帅仕相马车炮兵"
    private val blkCh = "将士象马车炮卒"

    private val linePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#5C3D1E"); strokeWidth = 2f; style = Paint.Style.STROKE
    }
    private val boardPaint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val panelPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.parseColor("#EBD09A") }
    private val gridRect = RectF()

    private val selPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.parseColor("#1F6FEB"); style = Paint.Style.STROKE; strokeWidth = 4f }
    private val dotPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.parseColor("#1F6FEB"); style = Paint.Style.FILL }
    private val capPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.parseColor("#D83A2E"); style = Paint.Style.STROKE; strokeWidth = 4f }
    private val lastPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.parseColor("#C99A2E"); style = Paint.Style.STROKE; strokeWidth = 3f }
    private val hintPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.parseColor("#1E9E5A"); style = Paint.Style.STROKE; strokeWidth = 5f }
    private val hintDotPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.parseColor("#1E9E5A"); style = Paint.Style.FILL }
    private val checkPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.parseColor("#E53935"); style = Paint.Style.FILL; alpha = 60 }
    private val textPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        textAlign = Paint.Align.CENTER; isFakeBoldText = true
    }
    private val riverPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#7A5228"); textAlign = Paint.Align.CENTER; isFakeBoldText = true
    }

    private var cell = 60f
    private var x0 = 0f
    private var y0 = 0f

    override fun onMeasure(widthMeasureSpec: Int, heightMeasureSpec: Int) {
        val w = MeasureSpec.getSize(widthMeasureSpec)
        val h = MeasureSpec.getSize(heightMeasureSpec)
        // 棋盘网格 8 格宽 × 9 格高，预留棋子半径边距
        val side = min(w, (h * 8.0 / 9.0).toInt())
        setMeasuredDimension(side, (side * 9.0 / 8.0).toInt())
    }

    private fun layout() {
        val w = width.toFloat(); val h = height.toFloat()
        val margin = min(w, h) * 0.075f
        cell = min((w - margin * 2) / 8f, (h - margin * 2) / 9f)
        x0 = (w - 8 * cell) / 2f
        y0 = (h - 9 * cell) / 2f
    }

    private fun px(c: Int) = x0 + c * cell
    private fun py(r: Int) = y0 + r * cell

    override fun onDraw(canvas: Canvas) {
        layout()
        val ctl = controller ?: return

        // 木纹底
        boardPaint.shader = LinearGradient(0f, 0f, 0f, height.toFloat(),
            Color.parseColor("#EBD09A"), Color.parseColor("#D8AB66"), Shader.TileMode.CLAMP)
        canvas.drawRect(0f, 0f, width.toFloat(), height.toFloat(), boardPaint)
        // 棋盘盘面
        canvas.drawRect(x0, y0, x0 + 8 * cell, y0 + 9 * cell, panelPaint)

        drawGrid(canvas)
        drawRiver(canvas)
        drawPieces(canvas, ctl)
        drawHighlights(canvas, ctl)
    }

    private fun drawGrid(canvas: Canvas) {
        // 外框
        canvas.drawRect(x0, y0, x0 + 8 * cell, y0 + 9 * cell, linePaint)
        for (c in 0..8) {
            canvas.drawLine(px(c), y0, px(c), y0 + 9 * cell, linePaint)
        }
        for (r in 0..9) {
            canvas.drawLine(x0, py(r), x0 + 8 * cell, py(r), linePaint)
        }
        // 九宫斜线
        val diag = Paint(linePaint).apply { strokeWidth = 2f }
        canvas.drawLine(px(3), py(0), px(5), py(2), diag)
        canvas.drawLine(px(5), py(0), px(3), py(2), diag)
        canvas.drawLine(px(3), py(7), px(5), py(9), diag)
        canvas.drawLine(px(5), py(7), px(3), py(9), diag)
    }

    private fun drawRiver(canvas: Canvas) {
        riverPaint.textSize = cell * 0.5f
        val midY = (py(4) + py(5)) / 2f
        canvas.drawText("楚 河", x0 + 2 * cell, midY + cell * 0.18f, riverPaint)
        canvas.drawText("汉 界", x0 + 6 * cell, midY + cell * 0.18f, riverPaint)
    }

    private fun pieceChar(p: Int): String {
        val t = absv(p)
        return if (p > 0) redCh[t - 1].toString() else blkCh[t - 1].toString()
    }

    private fun drawPieces(canvas: Canvas, ctl: GameController) {
        val b = ctl.board
        val radius = cell * 0.44f
        textPaint.textSize = radius * 1.05f
        for (r in 0 until 10) for (c in 0 until 9) {
            val p = b.b[r][c]
            if (p == 0) continue
            val cx = px(c); val cy = py(r)

            // 阴影
            val shadow = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.argb(60, 0, 0, 0); style = Paint.Style.FILL }
            canvas.drawCircle(cx + 2f, cy + 3f, radius, shadow)

            val red = p > 0
            val disc = RadialGradient(cx - radius * 0.3f, cy - radius * 0.3f, radius * 1.2f,
                Color.parseColor("#FFF7E8"), Color.parseColor("#EFD9AE"), Shader.TileMode.CLAMP)
            val discPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { shader = disc; style = Paint.Style.FILL }
            canvas.drawCircle(cx, cy, radius, discPaint)

            val ring = Paint(Paint.ANTI_ALIAS_FLAG).apply {
                color = if (red) Color.parseColor("#B3261E") else Color.parseColor("#333333")
                style = Paint.Style.STROKE; strokeWidth = 2.5f
            }
            canvas.drawCircle(cx, cy, radius, ring)

            textPaint.color = if (red) Color.parseColor("#B3261E") else Color.parseColor("#2B2B2B")
            canvas.drawText(pieceChar(p), cx, cy + textPaint.textSize * 0.36f, textPaint)
        }
    }

    private fun drawHighlights(canvas: Canvas, ctl: GameController) {
        val b = ctl.board
        val radius = cell * 0.44f

        // 上一步
        val lm = ctl.lastMove
        if (!lm.isInvalid) {
            canvas.drawCircle(px(lm.fr), py(lm.fr), radius + cell * 0.06f, lastPaint)
            canvas.drawCircle(px(lm.tr), py(lm.tc), radius + cell * 0.06f, lastPaint)
        }

        // 被将军的将/帅
        if (ctl.checkSide != 0 && !ctl.gameOver) {
            val k = b.findKing(ctl.checkSide)
            if (k[0] >= 0) canvas.drawCircle(px(k[1]), py(k[0]), radius + cell * 0.05f, checkPaint)
        }

        // 选中 + 合法着法
        if (ctl.selR >= 0) {
            canvas.drawCircle(px(ctl.selC), py(ctl.selR), radius + cell * 0.05f, selPaint)
            for (m in ctl.selTargets) {
                val cx = px(m.tc); val cy = py(m.tr)
                if (b.b[m.tr][m.tc] != 0) {
                    canvas.drawCircle(cx, cy, radius + cell * 0.06f, capPaint)
                } else {
                    canvas.drawCircle(cx, cy, cell * 0.11f, dotPaint)
                }
            }
        }

        // 提示：绿圈 + 连线
        val hm = ctl.hintMove
        if (!hm.isInvalid) {
            canvas.drawLine(px(hm.fc), py(hm.fr), px(hm.tc), py(hm.tc), hintPaint)
            canvas.drawCircle(px(hm.fc), py(hm.fr), radius + cell * 0.06f, hintPaint)
            canvas.drawCircle(px(hm.tc), py(hm.tc), radius + cell * 0.06f, hintPaint)
            canvas.drawCircle(px(hm.tc), py(hm.tc), cell * 0.12f, hintDotPaint)
        }
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        if (event.action == MotionEvent.ACTION_DOWN) {
            val c = ((event.x - x0) / cell).roundToInt()
            val r = ((event.y - y0) / cell).roundToInt()
            if (r in 0..9 && c in 0..8) {
                // 命中容差：距交点不超过半格
                if (abs(event.x - px(c)) <= cell * 0.5 && abs(event.y - py(r)) <= cell * 0.5) {
                    onTap?.invoke(r, c)
                    return true
                }
            }
        }
        return super.onTouchEvent(event)
    }

    private fun Float.roundToInt(): Int = Math.round(this)

    /** 供残局载入等场景直接取子（便于测试/调试）。 */
    fun pieceAt(r: Int, c: Int): Int = controller?.board?.b?.getOrNull(r)?.getOrNull(c) ?: 0
}
