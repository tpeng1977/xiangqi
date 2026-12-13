package com.xiangqi.app.engine

/**
 * 一步着法。坐标为 (row, col)：行 0..9（上黑下红），列 0..8（左→右）。
 * captured 为目标格原棋子（0 表示空），棋子取值规则见 [Board]。
 */
data class Move(
    var fr: Int,
    var fc: Int,
    var tr: Int,
    var tc: Int,
    var captured: Int
) {
    val isInvalid: Boolean get() = fr < 0
    companion object {
        val INVALID = Move(-1, -1, -1, -1, 0)
    }
}
