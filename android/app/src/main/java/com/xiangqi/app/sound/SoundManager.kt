package com.xiangqi.app.sound

import android.content.Context
import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioTrack
import android.media.SoundPool
import com.xiangqi.app.R
import kotlin.math.PI
import kotlin.math.sin

/**
 * 音效管理：落子 / 吃子 / 将军（人声“将”）/ 红胜 / 黑胜 / 和棋。
 * 短音与终局旋律在运行时合成 PCM（与 Windows 版波形一致），将军人声取自 res/raw/jiang.wav。
 */
class SoundManager(context: Context) {
    private val sr = 22050
    private val soundPool: SoundPool

    init {
        soundPool = SoundPool.Builder()
            .setMaxStreams(2)
            .setAudioAttributes(
                AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_GAME)
                    .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                    .build()
            )
            .build()
        soundPool.load(context, R.raw.jiang, 1)
    }

    private fun tone(f0: Double, f1: Double, ms: Int): ShortArray {
        val n = (sr * ms / 1000.0).toInt()
        val out = ShortArray(n)
        for (i in 0 until n) {
            val t = i.toDouble() / sr
            val freq = f0 + (f1 - f0) * t / (ms / 1000.0)
            val env = when {
                i < n * 0.04 -> i / (n * 0.04)
                else -> 1.0 - (i - n * 0.04) / (n * 0.30)
            }.coerceAtLeast(0.0)
            val v = sin(2 * PI * freq * t) * env
            out[i] = (v * 96 * 256).toInt().coerceIn(-32768, 32767).toShort()
        }
        return out
    }

    private fun melody(freqs: FloatArray, noteMs: Int, gapMs: Int): ShortArray {
        val note = sr * noteMs / 1000
        val gap = sr * gapMs / 1000
        val total = sr * (freqs.size * noteMs + (freqs.size - 1) * gapMs) / 1000
        val out = ShortArray(total)
        var pos = 0
        for (f in freqs) {
            for (k in 0 until note) {
                if (pos >= total) break
                val t = pos.toDouble() / sr
                val env = when {
                    k < note * 0.12 -> k / (note * 0.12)
                    else -> 1.0 - (k - note * 0.12) / (note * 0.55)
                }.coerceAtLeast(0.0)
                out[pos++] = (sin(2 * PI * f * t) * env * 96 * 256).toInt()
                    .coerceIn(-32768, 32767).toShort()
            }
            repeat(gap) { if (pos < total) out[pos++] = 0 }
        }
        return out
    }

    private fun playPcm(pcm: ShortArray) {
        if (pcm.isEmpty()) return
        val bytes = pcm.size * 2
        val minBuf = AudioTrack.getMinBufferSize(sr, AudioFormat.CHANNEL_OUT_MONO, AudioFormat.ENCODING_PCM_16BIT)
        val track = AudioTrack.Builder()
            .setAudioAttributes(
                AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_GAME)
                    .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
                    .build()
            )
            .setAudioFormat(
                AudioFormat.Builder()
                    .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                    .setSampleRate(sr)
                    .setChannelMask(AudioFormat.CHANNEL_OUT_MONO)
                    .build()
            )
            .setBufferSizeInBytes(maxOf(bytes, minBuf))
            .build()
        track.play()
        val chunk = ShortArray(1024)
        var offset = 0
        while (offset < pcm.size) {
            val len = minOf(chunk.size, pcm.size - offset)
            System.arraycopy(pcm, offset, chunk, 0, len)
            track.write(chunk, 0, len)
            offset += len
        }
        track.stop()
        track.release()
    }

    fun move() = playPcm(tone(900.0, 1400.0, 70))
    fun capture() = playPcm(tone(520.0, 300.0, 130))
    fun check() = soundPool.play(1, 1f, 1f, 1, 0, 1f)
    fun winRed() = playPcm(melody(floatArrayOf(261.6f, 329.6f, 392.0f, 523.2f), 130, 20))
    fun winBlack() = playPcm(melody(floatArrayOf(261.6f, 196.0f, 164.8f, 130.8f), 180, 30))
    fun drawGame() = playPcm(melody(floatArrayOf(329.6f, 220.0f), 260, 60))

    fun release() = soundPool.release()
}
