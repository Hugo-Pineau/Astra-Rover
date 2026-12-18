package com.astrarover.app

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.util.AttributeSet
import android.view.View

/**
 * Tête de robot animée : deux yeux (clignement, regard selon le mouvement),
 * bouche selon l'état. États : idle, happy (connecté), moving, obstacle, lowbat, error.
 */
class FaceView @JvmOverloads constructor(
    ctx: Context, attrs: AttributeSet? = null
) : View(ctx, attrs) {

    enum class State { IDLE, HAPPY, MOVING, OBSTACLE, LOWBAT, ERROR }

    var state: State = State.IDLE
        set(v) { field = v; invalidate() }
    /** direction du regard : dx,dy dans [-1,1] (ex. vx,vy du joystick) */
    var lookX = 0f; var lookY = 0f
        set(v) { field = v; invalidate() }

    private val bgPaint = Paint().apply { color = Color.parseColor("#0f1420"); isAntiAlias = true }
    private val panelPaint = Paint().apply { color = Color.parseColor("#1e2739"); isAntiAlias = true }
    private val rimPaint = Paint().apply { color = Color.parseColor("#2a3550"); style = Paint.Style.STROKE; strokeWidth = 6f; isAntiAlias = true }
    private val eyeWhite = Paint().apply { color = Color.WHITE; isAntiAlias = true }
    private val pupil = Paint().apply { color = Color.parseColor("#0f1420"); isAntiAlias = true }
    private val glow = Paint().apply { color = Color.parseColor("#4ade80"); isAntiAlias = true }
    private val mouthPaint = Paint().apply { color = Color.parseColor("#4ade80"); style = Paint.Style.STROKE; strokeWidth = 10f; strokeCap = Paint.Cap.ROUND; isAntiAlias = true }

    private var blink = 0f          // 0 = ouvert, 1 = fermé
    private var t = 0f

    override fun onDraw(c: Canvas) {
        super.onDraw(c)
        t += 0.016f
        // clignement toutes les ~3 s
        blink = if ((t % 3.0f) > 2.85f) 1f else 0f

        val w = width.toFloat(); val h = height.toFloat()
        c.drawRect(0f, 0f, w, h, bgPaint)
        val m = minOf(w, h) * 0.06f
        val rect = RectF(m, m, w - m, h - m)
        c.drawRoundRect(rect, 40f, 40f, panelPaint)
        c.drawRoundRect(rect, 40f, 40f, rimPaint)

        val eyeY = h * 0.42f
        val eyeDX = w * 0.16f
        val eyeR = minOf(w, h) * 0.10f
        val cx = w / 2f

        val eyeColor = when (state) {
            State.ERROR -> Color.parseColor("#f87171")
            State.OBSTACLE -> Color.parseColor("#fbbf24")
            State.LOWBAT -> Color.parseColor("#fbbf24")
            else -> Color.parseColor("#4ade80")
        }
        glow.color = eyeColor
        eyeWhite.color = Color.WHITE

        for (side in listOf(-1f, 1f)) {
            val ex = cx + side * eyeDX
            val ry = eyeR * (1f - 0.85f * blink)
            c.drawOval(RectF(ex - eyeR, eyeY - eyeR, ex + eyeR, eyeY + eyeR), eyeWhite)
            // pupille suit le regard
            val px = ex + lookX * eyeR * 0.45f
            val py = eyeY + lookY * eyeR * 0.45f + blink * eyeR * 0.7f
            val pr = eyeR * 0.42f * (1f - 0.8f * blink)
            c.drawCircle(px, py, pr.coerceAtLeast(1f), pupil)
            // reflet
            c.drawCircle(px - pr * 0.3f, py - pr * 0.3f, pr * 0.25f, glow)
        }

        // bouche selon l'état
        val mw = w * 0.22f; val my = h * 0.72f
        mouthPaint.color = eyeColor
        when (state) {
            State.HAPPY -> { // sourire
                c.drawArc(RectF(cx - mw, my - mw * 0.4f, cx + mw, my + mw), 20f, 140f, false, mouthPaint)
            }
            State.MOVING -> { // bouche en "O" (concentré)
                mouthPaint.style = Paint.Style.FILL
                c.drawCircle(cx, my, mw * 0.35f, mouthPaint)
                mouthPaint.style = Paint.Style.STROKE
            }
            State.OBSTACLE, State.ERROR -> { // bouche en zigzag / ligne haute
                mouthPaint.style = Paint.Style.STROKE
                val p = android.graphics.Path()
                p.moveTo(cx - mw, my)
                p.lineTo(cx - mw * 0.5f, my - mw * 0.25f)
                p.lineTo(cx, my)
                p.lineTo(cx + mw * 0.5f, my - mw * 0.25f)
                p.lineTo(cx + mw, my)
                c.drawPath(p, mouthPaint)
            }
            State.LOWBAT -> { // ligne droite, triste
                c.drawArc(RectF(cx - mw, my + mw * 0.5f, cx + mw, my + mw * 1.3f), 200f, 140f, false, mouthPaint)
            }
            State.IDLE -> { // légère courbe neutre
                c.drawArc(RectF(cx - mw, my - mw * 0.2f, cx + mw, my + mw * 0.6f), 30f, 120f, false, mouthPaint)
            }
        }
    }

    override fun onAttachedToWindow() {
        super.onAttachedToWindow()
        postInvalidateOnAnimation()
        val handler = android.os.Handler(android.os.Looper.getMainLooper())
        handler.post(object : Runnable {
            override fun run() { invalidate(); handler.postDelayed(this, 16) }
        })
    }
}
