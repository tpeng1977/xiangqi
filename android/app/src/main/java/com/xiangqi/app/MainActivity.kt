package com.xiangqi.app

import android.content.res.ColorStateList
import android.graphics.Color
import android.os.Bundle
import android.view.View
import android.widget.LinearLayout
import androidx.appcompat.app.AppCompatActivity
import androidx.lifecycle.lifecycleScope
import com.google.android.material.button.MaterialButton
import com.google.android.material.dialog.MaterialAlertDialogBuilder
import com.xiangqi.app.databinding.ActivityMainBinding
import com.xiangqi.app.engine.Engine
import com.xiangqi.app.engine.GameController
import com.xiangqi.app.engine.GameEvent
import com.xiangqi.app.engine.Endgames
import com.xiangqi.app.engine.sideOf
import com.xiangqi.app.sound.SoundManager
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

class MainActivity : AppCompatActivity() {

    private lateinit var binding: ActivityMainBinding
    private val controller = GameController()
    private lateinit var sound: SoundManager

    private var aiJob: Job? = null
    private var hintJob: Job? = null
    @Volatile private var aiThinking = false
    @Volatile private var hintThinking = false

    private val levelButtons = ArrayList<MaterialButton>()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        binding = ActivityMainBinding.inflate(layoutInflater)
        setContentView(binding.root)
        sound = SoundManager(this)

        binding.boardView.controller = controller
        binding.boardView.onTap = ::onBoardTap

        buildLevelChips()
        bindActions()
        refresh()
        if (controller.isAITurn()) startAI()
    }

    private fun buildLevelChips() {
        val container = binding.levelChips
        controller.let { ctl ->
            for (i in 1..6) {
                val b = MaterialButton(this, null, 0).apply {
                    text = GameController.LEVEL_NAMES[i - 1]
                    textSize = 13f
                    val pad = dp(10)
                    setPadding(pad, dp(6), pad, dp(6))
                    layoutParams = LinearLayout.LayoutParams(
                        LinearLayout.LayoutParams.WRAP_CONTENT,
                        LinearLayout.LayoutParams.WRAP_CONTENT
                    ).apply { marginEnd = dp(6) }
                    setOnClickListener {
                        ctl.difficulty = i
                        ctl.engine.level = i
                        refresh()
                    }
                }
                levelButtons.add(b)
                container.addView(b)
            }
        }
    }

    private fun bindActions() {
        binding.modeRed.setOnClickListener { setMode(0) }
        binding.modeBlack.setOnClickListener { setMode(1) }
        binding.mode2p.setOnClickListener { setMode(2) }
        binding.btnNew.setOnClickListener { onNewGame() }
        binding.btnUndo.setOnClickListener { onUndo() }
        binding.btnHint.setOnClickListener { requestHint() }
        binding.btnEg.setOnClickListener { openEndgameDialog() }
    }

    private fun setMode(mode: Int) {
        cancelThinking()
        controller.mode = mode
        controller.newGame()
        refresh()
        if (controller.isAITurn()) startAI()
    }

    private fun onNewGame() {
        cancelThinking()
        controller.newGame()
        refresh()
        if (controller.isAITurn()) startAI()
    }

    private fun onUndo() {
        cancelThinking()
        controller.undo()
        refresh()
        if (controller.isAITurn() && !controller.gameOver) startAI()
    }

    private fun onBoardTap(r: Int, c: Int) {
        val ctl = controller
        if (ctl.gameOver || aiThinking) return
        if (!ctl.humanTurn()) return
        val p = ctl.board.b[r][c]

        if (ctl.selR >= 0) {
            ctl.selTargets.firstOrNull { it.tr == r && it.tc == c }?.let {
                val ev = ctl.applyMove(it)
                playEvent(ev)
                afterMove()
                return
            }
            if (sideOf(p) == ctl.sideToMove) select(r, c) else ctl.clearSelection()
        } else if (sideOf(p) == ctl.sideToMove) {
            select(r, c)
        }
        refresh()
    }

    private fun select(r: Int, c: Int) {
        val ctl = controller
        ctl.selR = r; ctl.selC = c
        ctl.selTargets.clear()
        ctl.selTargets.addAll(ctl.legalTargets(r, c))
    }

    private fun afterMove() {
        refresh()
        if (controller.isAITurn() && !controller.gameOver) startAI()
    }

    private fun startAI() {
        val ctl = controller
        aiThinking = true
        refresh()
        aiJob = lifecycleScope.launch(Dispatchers.Default) {
            val e = ctl.engine
            e.stop = false
            e.level = ctl.difficulty
            e.think(ctl.board, ctl.sideToMove)
            val mv = e.best
            withContext(Dispatchers.Main) {
                aiThinking = false
                if (!mv.isInvalid) {
                    val ev = ctl.applyMove(mv)
                    playEvent(ev)
                }
                refresh()
                if (ctl.isAITurn() && !ctl.gameOver) startAI()
            }
        }
    }

    private fun requestHint() {
        val ctl = controller
        if (ctl.gameOver || aiThinking || hintThinking) return
        if (!ctl.humanTurn()) return
        hintThinking = true
        refresh()
        hintJob = lifecycleScope.launch(Dispatchers.Default) {
            val e = Engine()
            e.level = ctl.difficulty
            e.think(ctl.board, ctl.sideToMove)
            val mv = e.best
            withContext(Dispatchers.Main) {
                hintThinking = false
                ctl.hintMove = mv
                refresh()
            }
        }
    }

    private fun openEndgameDialog() {
        cancelThinking()
        val labels = Endgames.all.map { eg ->
            (if (eg.danger) "险 " else "") + eg.name
        }.toTypedArray()
        MaterialAlertDialogBuilder(this)
            .setTitle(R.string.endgame_title)
            .setItems(labels) { _, which ->
                controller.loadEndgame(which)
                refresh()
                if (controller.isAITurn()) startAI()
            }
            .show()
    }

    private fun playEvent(ev: GameEvent) {
        when (ev) {
            GameEvent.MOVE -> sound.move()
            GameEvent.CAPTURE -> sound.capture()
            GameEvent.CHECK -> sound.check()
            GameEvent.WIN_RED -> sound.winRed()
            GameEvent.WIN_BLACK -> sound.winBlack()
            GameEvent.DRAW -> sound.drawGame()
            GameEvent.NONE -> {}
        }
    }

    private fun cancelThinking() {
        controller.engine.stop = true
        aiJob?.cancel(); hintJob?.cancel()
        aiThinking = false; hintThinking = false
    }

    private fun refresh() {
        val ctl = controller
        binding.statusText.text = when {
            aiThinking -> "AI 思考中…"
            ctl.currentEg >= 0 -> ctl.endgameStatus(ctl.currentEg)
            else -> ctl.statusText()
        }
        binding.moveLog.text = ctl.moveLog.joinToString("\n")
        binding.logScroll.post { binding.logScroll.fullScroll(View.FOCUS_DOWN) }

        styleButton(binding.modeRed, ctl.mode == 0)
        styleButton(binding.modeBlack, ctl.mode == 1)
        styleButton(binding.mode2p, ctl.mode == 2)

        levelButtons.forEachIndexed { i, b -> styleButton(b, ctl.difficulty == i + 1) }
        binding.boardView.invalidate()
    }

    private fun styleButton(b: MaterialButton, active: Boolean) {
        b.backgroundTintList = ColorStateList.valueOf(
            if (active) Color.parseColor("#B3261E") else Color.parseColor("#F1E3C6")
        )
        b.setTextColor(if (active) Color.WHITE else Color.parseColor("#2B2B2B"))
    }

    private fun dp(v: Int) = (v * resources.displayMetrics.density).toInt()

    override fun onDestroy() {
        cancelThinking()
        sound.release()
        super.onDestroy()
    }
}
